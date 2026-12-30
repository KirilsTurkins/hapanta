#include "standard/data/providers.hpp"
#include "standard/data/exports.hpp"
#include "standard/system/process.hpp"
#include "standard/system/program.hpp"
#include "standard/system/process_usage.hpp"
#include "standard/security/grant.hpp"
#include "standard/data/sequence.hpp"
#include "standard/system/child.hpp"

#include <filesystem>
#include <thread>

namespace hap::rt::lib {
namespace {
namespace fs = std::filesystem;
struct Environment final : Opaque {
    Fields snapshot;
};
struct Pipe {
    NativeHandle read, write;
    explicit Pipe(SECURITY_ATTRIBUTES& attr, bool input = false, DWORD capacity = 0) {
        require(CreatePipe(&read.value, &write.value, &attr, capacity) != FALSE, "cannot allocate output pipe");
        require(SetHandleInformation(input ? write.value : read.value, HANDLE_FLAG_INHERIT, 0) != FALSE,
                "cannot restrict output pipe");
    }
    void drain(std::string& data, size_t limit) {
        DWORD readable = 0;
        char buf[8192];
        if (!PeekNamedPipe(read.value, nullptr, 0, nullptr, &readable, nullptr)) {
            require(GetLastError() == ERROR_BROKEN_PIPE, "cannot read process output");
            return;
        }
        while (readable) {
            require(readable <= limit - data.size(), "child output limit exceeded");
            DWORD n = 0;
            require(ReadFile(read.value, buf, std::min<DWORD>(sizeof(buf), readable), &n, nullptr) && n,
                    "cannot read process output");
            data.append(buf, n);
            readable -= n;
        }
    }
};
} // namespace
namespace {
// The library supplies checked name/value pairs. Windows requires an
// ordinal, case-insensitive ordering and a double-NUL UTF-16 terminator.
std::wstring environment_block(const V& entries) {
    auto compare = [](const std::wstring& left, const std::wstring& right) {
        return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    };
    std::map<std::wstring, std::wstring, decltype(compare)> sorted(compare);
    for (const auto& entry : items(entries)) {
        auto key = wide(string(field(entry, "name")));
        auto value = wide(string(field(entry, "value")));
        require(sorted.emplace(std::move(key), std::move(value)).second, "duplicate child variable");
    }
    std::wstring vars;
    for (const auto& [name, value] : sorted) {
        vars += name + L"=" + value;
        vars.push_back(0);
    }
    if (vars.empty())
        vars.push_back(0);
    vars.push_back(0);
    return vars;
}
} // namespace
ProcessResult run_child(const fs::path& executable, const Strings& args, size_t limit,
                        std::chrono::milliseconds timeout, const fs::path& cwd) {
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    Pipe output(security), error(security);
    NativeHandle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security,
                                   OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    require(bool(input), "missing child input");
    HANDLE handles[]{input.value, output.write.value, error.write.value};
    auto [child, group] = launch_child(executable, args, cwd.empty() ? executable.parent_path() : cwd,
                                       nullptr, handles);
    output.write.close();
    error.write.close();
    ProcessResult result{};
    auto end = Monotonic::now() + timeout;
    try {
        for (;;) {
            context.poll();
            output.drain(result.output, limit);
            error.drain(result.error, limit);
            auto state = WaitForSingleObject(child.value, 5);
            if (state == WAIT_OBJECT_0)
                break;
            require(state == WAIT_TIMEOUT && Monotonic::now() < end, "child deadline exceeded");
        }
        output.drain(result.output, limit);
        error.drain(result.error, limit);
    } catch (...) {
        TerminateJobObject(group.value, 1);
        WaitForSingleObject(child.value, INFINITE);
        throw;
    }
    DWORD code{};
    require(GetExitCodeProcess(child.value, &code) != FALSE, "missing child status");
    result.status = code;
    return result;
}
HAP_GRANT(spawn) {
    return program_grant(value, [](const std::string& path) {
        fs::path file(wide(path));
        require(file.is_absolute() && file.extension() == L".exe" && fs::is_regular_file(file),
                "spawn requires a provisioned absolute executable");
        return file;
    });
}
HAP_GRANT(env) {
    auto environment = std::make_shared<Environment>();
    std::string_view names = value;
    while (!names.empty()) {
        auto sep = names.find(',');
        auto name = std::string(names.substr(0, sep));
        require(!name.empty() && name.find('=') == name.npos, "invalid environment grant");
        wchar_t data[32768];
        SetLastError(ERROR_SUCCESS);
        auto n = GetEnvironmentVariableW(wide(name).c_str(), data, 32768);
        require(n < 32768, "environment value too long");
        if (n || GetLastError() == ERROR_SUCCESS)
            environment->snapshot[name] = text(narrow({data, n}));
        if (sep == names.npos)
            break;
        names.remove_prefix(sep + 1);
    }
    return resource(environment);
}
HAP_STD(osenvironment,Read) {
    auto env = handle<Environment>(a);
    if (b.kind == Kind::unit)
        return record(env->snapshot);
    auto it = env->snapshot.find(string(b));
    return it == env->snapshot.end() ? outcome("absent") : tag("present", it->second);
}

namespace {
struct Interactive final : Opaque {
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    Pipe input{security, true, 65536}, output{security, false, 65536}, error{security};
    ChildProcess child;
    Monotonic::time_point deadline;
    size_t limit, sent = 0, out = 0, err = 0;
    std::string stdoutBytes, stderrBytes;

    std::shared_ptr<Interactive> peer;
    size_t readers = 0;

    static NativeHandle inherit(HANDLE pipe) {
        NativeHandle copy;
        auto self = GetCurrentProcess();
        require(DuplicateHandle(self, pipe, self, &copy.value, 0, TRUE, DUPLICATE_SAME_ACCESS) != FALSE,
                "cannot connect process pipes");
        return copy;
    }
    Interactive(const Program& program, const V& options, std::wstring vars,
                std::shared_ptr<Interactive> other = {})
        : deadline(Monotonic::now() + std::chrono::milliseconds(count(field(options, "timeoutMs")))),
          limit(count(field(options, "limit"))) {
        DWORD_PTR mask = 0;
        if (has(options, "processor")) {
            auto cpu = count(field(options, "processor"));
            DWORD_PTR allowed{}, system{};
            require(cpu < 8 * sizeof(mask) && GetProcessAffinityMask(GetCurrentProcess(), &allowed, &system),
                    "invalid processor");
            mask = DWORD_PTR{1} << cpu;
            require((mask & allowed) != 0, "processor unavailable");
        }
        if (other) {
            require(!other->peer && other->stdoutBytes.empty() && other->input.write && !other->pump() &&
                        other->stdoutBytes.empty(), "peer unavailable");
            input.read = inherit(other->output.read.value);
            output.write = inherit(other->input.write.value);
            input.write.close();
            output.read.close();
            deadline = std::min(deadline, other->deadline);
        }
        HANDLE pipes[]{input.read.value, output.write.value, error.write.value};
        child = launch_child(program.file, string_vector(field(options, "args")), program.directory,
                             vars.data(), pipes, mask);
        input.read.close();
        output.write.close();
        peer = std::move(other);
        if (peer)
            ++peer->readers;
    }
    void detach() {
        if (peer) {
            --peer->readers;
            peer.reset();
        }
    }
    ~Interactive() override { detach(); }
    void drain() {
        if (!peer && !readers)
            output.drain(stdoutBytes, limit - out);
        error.drain(stderrBytes, limit - err);
    }
    void stop() {
        if (child.job) {
            TerminateJobObject(child.job.value, 1);
            child.job.close();
        }
    }
    bool pump() {
        context.poll();
        drain();
        auto state = WaitForSingleObject(child.process.value, 0);
        if (state == WAIT_OBJECT_0) {
            drain();
            return true;
        }
        require(state == WAIT_TIMEOUT && Monotonic::now() < deadline, "child deadline exceeded");
        return false;
    }
    V send(const V& payload) {
        auto data = octet_view(payload);
        if (!input.write)
            return outcome("closed");
        if (data.size() > limit - sent)
            return outcome("limit");
        if (data.empty())
            return tag("written", natural(0));
        NativeHandle done(CreateEventW(nullptr, TRUE, FALSE, nullptr));
        if (!done)
            return outcome("childFailed");
        DWORD n{};
        // A synchronous pipe can fill before the peer reads. Pump stdout and
        // stderr concurrently. Kill the job before joining on cancellation.
        std::jthread writer([&] {
            WriteFile(input.write.value, data.data(), static_cast<DWORD>(data.size()), &n, nullptr);
            SetEvent(done.value);
        });
        try {
            while (WaitForSingleObject(done.value, 5) != WAIT_OBJECT_0)
                if (pump())
                    stop();
        } catch (...) {
            stop();
            throw;
        }
        writer.join();
        sent += n;
        return tag(n == data.size() ? "written" : "writeFailed", natural(n));
    }
};
} // namespace
HAP_STD(pipes,Open) {
    auto program = handle<Program>(a);
    try {
        auto vars = environment_block(field(b, "environment"));
        return tag("opened", resource(std::make_shared<Interactive>(*program, b, std::move(vars))));
    } catch (const Fault&) {
        throw;
    } catch (const std::exception&) {
        return outcome("childFailed");
    }
}
HAP_STD(pipes,Transfer) {
    auto p = handle<Interactive>(a);
    auto op = string(field(b, "operation"));
    try {
        if (op == "usage") {
            if (p->pump())
                return outcome("closed");
            return process_usage(p->child.process.value, true);
        }
        if (op == "connect") {
            auto program = handle<Program>(field(b, "program"));
            auto plan = field(b, "plan");
            auto vars = environment_block(field(plan, "environment"));
            return tag("opened", resource(std::make_shared<Interactive>(*program, plan, std::move(vars), p)));
        }
        if (op == "stdout" && (p->peer || p->readers))
            return outcome("closed");
        if (op == "terminate")
            p->stop();
        if (op == "eof" || op == "wait")
            p->input.write.close();
        if (op == "eof")
            return outcome("closed");
        if (op == "write") {
            if (p->pump())
                return outcome("closed");
            return p->send(field(b, "bytes"));
        }
        if (op == "stdout" || op == "stderr") {
            auto& data = op == "stdout" ? p->stdoutBytes : p->stderrBytes;
            auto& used = op == "stdout" ? p->out : p->err;
            while (!p->pump() && data.empty())
                WaitForSingleObject(p->child.process.value, 1);
            if (data.empty())
                return outcome("end");
            used += data.size();
            return tag("bytes", bytes(std::exchange(data, std::string{})));
        }
        while (!p->pump())
            WaitForSingleObject(p->child.process.value, 5);
        DWORD status{};
        if (!GetExitCodeProcess(p->child.process.value, &status))
            return outcome("childFailed");
        return tag("status", natural(status));
    } catch (const Fault&) {
        throw;
    } catch (const std::exception&) {
        p->stop();
        return outcome("childFailed");
    }
}
HAP_STD(pipes,Close) {
    auto p = handle<Interactive>(b);
    p->stop();
    p->input.write.close();
    if (WaitForSingleObject(p->child.process.value, 5000) != WAIT_OBJECT_0)
        return tag("closeFailed", text("child"));
    p->detach();
    return outcome("closed");
}
} // namespace hap::rt::lib
