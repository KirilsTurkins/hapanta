#include "platform/posix/child.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/data/sequence.hpp"
#include "standard/data/unicode.hpp"
#include "standard/security/grant.hpp"
#include "standard/system/process.hpp"
#include "standard/system/program.hpp"
#include <array>
#include <cstdlib>
#include <mutex>
#include <poll.h>
#include <set>

namespace hap::rt::lib {
namespace {
namespace fs = std::filesystem;
using namespace std::chrono;
struct Environment final : Opaque {
    Fields snapshot;
};
Strings environment_block(const V& entries) {
    Strings lines;
    std::set<std::string> seen;
    for (const auto& item : items(entries)) {
        auto name = string(field(item, "name"));
        auto value = string(field(item, "value"));
        require(!name.empty() && name.find_first_of("=\0", 0, 2) == name.npos &&
                    value.find('\0') == value.npos,
                "invalid child variable");
        lines.push_back(name + "=" + value);
        // Keep the portable duplicate-name rule even on a case-sensitive host.
        for (char& c : name)
            if (c >= 'a' && c <= 'z')
                c = static_cast<char>(c - 'a' + 'A');
        require(seen.insert(std::move(name)).second, "duplicate child variable");
    }
    return lines;
}
struct Capture {
    posix::Descriptor pipe;
    size_t seen = 0;
    std::string data;
    void read_available(size_t limit) {
        std::array<char, 16384> block{};
        while (pipe) {
            auto n = ::read(pipe.fd, block.data(), block.size());
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
                return;
            require(n >= 0, "cannot read process output");
            if (!n) {
                pipe.close();
                return;
            }
            auto size = static_cast<size_t>(n);
            require(size <= limit - seen, "child output limit exceeded");
            data.append(block.data(), size);
            seen += size;
        }
    }
};
struct Interactive final : Opaque {
    posix::Child child;
    std::mutex guard;
    posix::Descriptor input;
    Capture output, error;
    Monotonic::time_point deadline;
    size_t limit, sent = 0;
    Interactive(const fs::path& executable, const Strings& args, const fs::path& cwd, const Strings* vars,
                size_t budget, milliseconds timeout)
        : deadline(Monotonic::now() + timeout), limit(budget) {
        posix::Pipe in, out, err;
        int handles[] = {in.reader.fd, out.writer.fd, err.writer.fd};
        posix::nonblocking(in.writer.fd);
        posix::nonblocking(out.reader.fd);
        posix::nonblocking(err.reader.fd);
        child.launch(executable, args, cwd, vars, handles);
        input = std::move(in.writer);
        output.pipe = std::move(out.reader);
        error.pipe = std::move(err.reader);
    }
    bool pump() {
        context.poll();
        output.read_available(limit);
        error.read_available(limit);
        if (child.finished()) {
            input.close();
            output.read_available(limit);
            error.read_available(limit);
            return true;
        }
        require(Monotonic::now() < deadline, "child deadline exceeded");
        return false;
    }
    void wait(bool writing = false) {
        pollfd ports[] = {
            {output.pipe.fd, POLLIN, 0}, {error.pipe.fd, POLLIN, 0}, {writing ? input.fd : -1, POLLOUT, 0}};
        int ms = static_cast<int>(
            std::clamp<int64_t>(ceil<milliseconds>(deadline - Monotonic::now()).count(), 0, 10));
        require(poll(ports, 3, ms) >= 0 || errno == EINTR, "cannot poll child pipes");
    }
    V send(const V& payload) {
        auto data = octet_view(payload);
        if (!input || pump())
            return outcome("closed");
        if (data.size() > limit - sent)
            return outcome("limit");
        size_t used = 0;
        while (used < data.size()) {
            auto n = ::write(input.fd, data.data() + used, data.size() - used);
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                if (pump())
                    break;
                wait(true);
                continue;
            }
            if (n <= 0)
                break;
            used += static_cast<size_t>(n);
        }
        sent += used;
        return tag(used == data.size() ? "written" : "writeFailed", natural(used));
    }
    void stop() {
        input.close();
        child.terminate();
    }
};
} // namespace
ProcessResult run_child(const fs::path& executable, const Strings& args, size_t limit, milliseconds timeout,
                        const fs::path& cwd) {
    Interactive p(executable, args, cwd.empty() ? executable.parent_path() : cwd, nullptr, limit, timeout);
    p.input.close();
    while (!p.pump())
        p.wait();
    return {p.child.status(), std::move(p.output.data), std::move(p.error.data)};
}

HAP_GRANT(spawn) {
    return program_grant(value, [](const std::string& path) {
        fs::path file(path);
        require(file.is_absolute() && fs::is_regular_file(file) && !access(file.c_str(), X_OK),
                "spawn requires a provisioned absolute executable");
        return file;
    });
}
HAP_GRANT(env) {
    auto env = std::make_shared<Environment>();
    std::string_view names = value;
    while (!names.empty()) {
        auto sep = names.find(',');
        auto key = std::string(names.substr(0, sep));
        require(!key.empty() && key.find_first_of("=\0", 0, 2) == key.npos, "invalid environment grant");
        if (const auto* raw = std::getenv(key.c_str())) {
            std::string value(raw);
            require(invalid_utf8(value) == value.npos, "environment value is not UTF-8");
            env->snapshot[key] = text(std::move(value));
        }
        if (sep == names.npos)
            break;
        names.remove_prefix(sep + 1);
    }
    return resource(env);
}
HAP_STD(osenvironment,Read){
    auto env = handle<Environment>(a);
    if (b.kind == Kind::unit)
        return record(env->snapshot);
    auto it = env->snapshot.find(string(b));
    return it == env->snapshot.end() ? outcome("absent") : tag("present", it->second);
}
HAP_STD(pipes,Open){
    auto program = handle<Program>(a);
    try {
        if (has(b, "processor"))
            return outcome("unavailable");
        auto vars = environment_block(field(b, "environment"));
        auto p = std::make_shared<Interactive>(program->file, string_vector(field(b, "args")),
                                               program->directory, &vars, count(field(b, "limit")),
                                               milliseconds(count(field(b, "timeoutMs"))));
        return tag("opened", resource(p));
    } catch (const Fault&) {
        throw;
    } catch (const std::exception&) {
        return outcome("childFailed");
    }
}
HAP_STD(pipes,Transfer){
    auto p = handle<Interactive>(a);
    std::lock_guard lock(p->guard);
    auto op = string(field(b, "operation"));
    try {
        if (op == "usage" || op == "connect")
            return outcome("unavailable");
        if (op == "terminate")
            p->stop();
        if (op == "eof" || op == "wait")
            p->input.close();
        if (op == "eof")
            return outcome("closed");
        if (op == "write")
            return p->send(field(b, "bytes"));
        if (op == "stdout" || op == "stderr") {
            auto& stream = op == "stdout" ? p->output : p->error;
            while (!p->pump() && stream.data.empty() && stream.pipe)
                p->wait();
            if (stream.data.empty())
                return outcome("end");
            return tag("bytes", bytes(std::exchange(stream.data, std::string{})));
        }
        while (!p->pump())
            p->wait();
        return tag("status", natural(static_cast<uint64_t>(p->child.status())));
    } catch (const Fault&) {
        throw;
    } catch (const std::exception&) {
        p->stop();
        return outcome("childFailed");
    }
}
HAP_STD(pipes,Close){
    auto p = handle<Interactive>(b);
    std::lock_guard lock(p->guard);
    p->stop();
    return outcome("closed");
}
} // namespace hap::rt::lib
