#include "standard/application/tool_port.hpp"
#include "standard/data/exports.hpp"
#include "standard/data/providers.hpp"
#include "standard/security/grant.hpp"
#ifdef _WIN32
#include "standard/system/child.hpp"
#else
#include "platform/posix/child.hpp"
#include <fcntl.h>
#include <poll.h>
#endif
#include "standard/data/unicode.hpp"
#include <thread>
#include "standard/system/process.hpp"

#include <fstream>

namespace hap::rt::lib {
namespace fs = std::filesystem;
using tool::path_text;
using tool::read_pipe;

namespace {
constexpr auto maximum = 8u * 1024 * 1024;

#ifdef _WIN32
using Channel = NativeHandle;
HANDLE raw(const Channel& c) {
    return c.value;
}
HANDLE input_handle() {
    return GetStdHandle(STD_INPUT_HANDLE);
}
fs::path host_path(const std::string& value) {
    return wide(value);
}
constexpr char program_name[] = "program.exe";
struct Pipe {
    NativeHandle parent, child;
    explicit Pipe(bool parent_reads) {
        SECURITY_ATTRIBUTES attr{sizeof(attr), nullptr, TRUE};
        auto& read = parent_reads ? parent : child;
        auto& write = parent_reads ? child : parent;
        require(CreatePipe(&read.value, &write.value, &attr, 0) &&
                    SetHandleInformation(parent.value, HANDLE_FLAG_INHERIT, 0),
                "cannot create debugger pipe");
    }
};
std::wstring child_environment(HANDLE commands, HANDLE events) {
    auto vars = GetEnvironmentStringsW();
    require(vars != nullptr, "cannot read process environment");
    struct Release {
        wchar_t* vars;
        ~Release() {
            FreeEnvironmentStringsW(vars);
        }
    } scope{vars};
    std::wstring result;
    constexpr std::wstring_view marker = L"HAPANTA_DEBUG_PORT=";
    for (auto* v = vars; *v;) {
        const std::wstring_view item(v);
        v += item.size() + 1;
        if (item.size() >= marker.size() &&
            CompareStringOrdinal(item.data(), static_cast<int>(marker.size()), marker.data(),
                                 static_cast<int>(marker.size()), TRUE) == CSTR_EQUAL)
            continue;
        result.append(item);
        result.push_back(0);
    }
    if (commands && events) {
        result.append(marker);
        result += std::to_wstring(reinterpret_cast<uintptr_t>(commands));
        result.push_back(L',');
        result += std::to_wstring(reinterpret_cast<uintptr_t>(events));
        result.push_back(0);
    }
    if (result.empty())
        result.push_back(0);
    result.push_back(0);
    return result;
}

struct Debuggee {
    tool::Scratch scratch;
    fs::path cwd, input_file;
    bool debug = true;
    Strings args;
    NativeHandle process, output, error, points, control, job;
    bool started() const {
        return bool(process);
    }
    std::string pending, stdout_tail, stderr_tail;
    unsigned channel = 0;

    void start() {
        require(!process, "program is already running");
        SECURITY_ATTRIBUTES attr{sizeof(attr), nullptr, TRUE};
        const auto* input_path = input_file.empty() ? L"NUL" : input_file.c_str();
        NativeHandle input(CreateFileW(input_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &attr,
                                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        require(bool(input), "cannot open program input");
        Pipe out(true), err(true), trace(true), commands(false);
        HANDLE handles[]{input.value, out.child.value, err.child.value, trace.child.value,
                         commands.child.value};
        auto vars =
            child_environment(debug ? commands.child.value : nullptr, debug ? trace.child.value : nullptr);
        auto child = launch_child(scratch.directory / "program.exe", args, cwd, vars.data(),
                                  std::span(handles).first(debug ? 5 : 3));
        process = std::move(child.process);
        job = std::move(child.job);
        output = std::move(out.parent);
        error = std::move(err.parent);
        if (debug) {
            points = std::move(trace.parent);
            control = std::move(commands.parent);
        }
    }
    std::optional<unsigned> exit_code() {
        if (WaitForSingleObject(process.value, 0) != WAIT_OBJECT_0)
            return {};
        DWORD code{};
        require(GetExitCodeProcess(process.value, &code), "cannot read program exit status");
        return code;
    }
    void send(char byte) {
        DWORD sent{};
        require(WriteFile(control.value, &byte, 1, &sent, nullptr) && sent == 1,
                "program has closed the debug channel");
    }
    ~Debuggee() {
        job.close();
        if (process)
            WaitForSingleObject(process.value, 5000);
    }
};
#else
using Channel = posix::Descriptor;
int raw(const Channel& c) {
    return c.fd;
}
int input_handle() {
    return STDIN_FILENO;
}
fs::path host_path(const std::string& value) {
    require(value.find('\0') == value.npos, "NUL in program path");
    return fs::path(value);
}
constexpr char program_name[] = "program";
struct Debuggee {
    tool::Scratch scratch;
    fs::path cwd, input_file;
    bool debug = true, launched = false;
    Strings args;
    Channel output, error, points, control;
    std::string pending, stdout_tail, stderr_tail;
    unsigned channel = 0;
    posix::Child process;
    bool started() const {
        return launched;
    }
    void start() {
        require(!launched, "program is already running");
        Channel input(::open(input_file.empty() ? "/dev/null" : input_file.c_str(), O_RDONLY | O_CLOEXEC));
        require(bool(input), "cannot open program input");
        posix::Pipe out, err, trace, commands;
        int handles[] = {input.fd, out.writer.fd, err.writer.fd, trace.writer.fd, commands.reader.fd};
        Strings vars;
        for (auto** cur = posix::process_environment(); *cur; ++cur)
            if (!std::string_view(*cur).starts_with("HAPANTA_DEBUG_PORT="))
                vars.emplace_back(*cur);
        if (debug)
            vars.emplace_back("HAPANTA_DEBUG_PORT=4,3");
        process.launch(scratch.directory / program_name, args, cwd, &vars,
                       std::span(handles).first(debug ? 5 : 3));
        output = std::move(out.reader);
        error = std::move(err.reader);
        if (debug) {
            points = std::move(trace.reader);
            control = std::move(commands.writer);
        }
        launched = true;
    }
    std::optional<unsigned> exit_code() {
        if (!process.finished())
            return {};
        return static_cast<unsigned>(process.status());
    }
    void send(char byte) {
        ssize_t sent;
        do {
            sent = ::write(control.fd, &byte, 1);
        } while (sent < 0 && errno == EINTR);
        require(sent == 1, "program has closed the debug channel");
    }
};
#endif

std::string output_text(std::string& tail, bool final) {
    size_t end = tail.size();
    if (!final && end) {
        size_t start = end - 1;
        while (start && (static_cast<unsigned char>(tail[start]) & 0xc0) == 0x80)
            --start;
        const auto first = static_cast<unsigned char>(tail[start]);
        const size_t width = first < 0xc2 || first > 0xf4 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
        if (end - start < width)
            end = start;
    }
    if (!end)
        return {};
    std::string out;
    auto bytes = std::string_view(tail).substr(0, end);
    for (size_t at = 0; at < bytes.size();) {
        auto bad = invalid_utf8(bytes.substr(at));
        if (bad == bytes.npos) {
            out.append(bytes.substr(at));
            break;
        }
        out.append(bytes.substr(at, bad));
        out.append("\xef\xbf\xbd");
        at += bad + 1;
    }
    tail.erase(0, end);
    return out;
}
std::optional<V> child_output(Channel& pipe, std::string& tail, std::string_view category) {
    if (!pipe)
        return std::nullopt;
    auto read = read_pipe(raw(pipe), "data", false);
    if (!read)
        return std::nullopt;
    const bool end = !has(*read, "data");
    if (!end)
        tail += octets(field(*read, "data"));
    else
        pipe.close();
    auto word = output_text(tail, end);
    if (word.empty())
        return std::nullopt;
    return tag("output",
               record({{"category", text(std::string(category))}, {"output", text(std::move(word))}}));
}
std::optional<V> trace(Debuggee& child) {
    if (child.points) {
        auto read = read_pipe(raw(child.points), "data", false);
        if (read && has(*read, "data"))
            child.pending += octets(field(*read, "data"));
        else if (read)
            child.points.close();
    }
    const auto end = child.pending.find('\n');
    if (end == child.pending.npos) {
        require(child.pending.size() <= maximum, "debug packet exceeds the transport limit");
        return std::nullopt;
    }
    auto packet = bytes(std::string_view(child.pending).substr(0, end));
    child.pending.erase(0, end + 1);
    return tag("trace", std::move(packet));
}
std::optional<V> next_event(Debuggee& child) {
    // Rotate sources so continuous console traffic cannot starve a stop.
    for (unsigned i = 0; i < 3; ++i) {
        const auto channel = child.channel++ % 3;
        auto next = channel == 0   ? trace(child)
                    : channel == 1 ? child_output(child.output, child.stdout_tail, "stdout")
                                   : child_output(child.error, child.stderr_tail, "stderr");
        if (next)
            return next;
    }
    auto code = child.exit_code();
    if (!code || child.output || child.error || child.points)
        return std::nullopt;
    return tag("exited", natural(*code));
}

struct DebugPort final : tool::Port {
    std::unique_ptr<Debuggee> child;

    V receive() {
        if (!child || !child->started())
            return input();
        const auto input = input_handle();
        for (;;) {
            context.poll();
            if (auto message = read_pipe(input, "input", false))
                return *message;
            if (auto event = next_event(*child)) {
                if (has(*event, "exited"))
                    child.reset();
                return *event;
            }
#ifdef _WIN32
            Sleep(5);
#else
            pollfd fds[] = {{input, POLLIN, 0},
                            {raw(child->points), POLLIN, 0},
                            {raw(child->output), POLLIN, 0},
                            {raw(child->error), POLLIN, 0}};
            require(poll(fds, 4, 10) >= 0 || errno == EINTR, "cannot receive debug events");
#endif
        }
    }
};
std::shared_ptr<DebugPort> debug_port(const V& arg) {
    auto port = std::dynamic_pointer_cast<DebugPort>(handle<tool::Port>(arg));
    require(bool(port), "process supervision requires a debug grant");
    return port;
}
} // namespace

HAP_GRANT(debug) {
    bare(value);
    return resource(std::make_shared<DebugPort>());
}

HAP_STD(debug,Receive) try {
    auto port = debug_port(a);
    auto session = port->claim();
    return port->receive();
} catch (const std::exception& e) {
    return tool::failure(e.what());
}

HAP_STD(supervision,Build) try {
    auto port = debug_port(a);
    auto session = port->claim();
    if (has(b, "failed"))
        return b;
    require(!port->child, "a program is already prepared");
    auto child = std::make_unique<Debuggee>();
    const auto cwd = field(b, "cwd");
    auto program = host_path(string(field(b, "program")));
    auto base = string(cwd).empty() ? fs::current_path() : fs::absolute(host_path(string(cwd)));
    program = fs::weakly_canonical(base / program);
    require(fs::is_directory(program) || (program.extension() == ".hap" && fs::is_regular_file(program)),
            "program must be a .hap source file or a Hapanta package directory");
    child->cwd = string(cwd).empty() ? (fs::is_directory(program) ? program : program.parent_path()) : base;
    require(fs::is_directory(child->cwd), "working directory does not exist");
    auto input = field(b, "input");
    if (!string(input).empty()) {
        child->input_file = child->cwd / host_path(string(input));
        require(fs::is_regular_file(child->input_file), "standard input file does not exist");
    }
    child->debug = truth(field(b, "checkpoints"));
    child->args = field(b, "args").get<Strings>();
    const auto sites = child->scratch.directory / "checkpoints";
    Strings options{"build", path_text(program), "-o", path_text(child->scratch.directory / program_name)};
    if (child->debug)
        options.insert(options.end(), {"--debug", "--debug-map", path_text(sites)});
    const auto grants = field(b, "grants");
    for (const auto& entry : grants.get<Strings>()) {
        options.emplace_back("--grant");
        options.push_back(entry);
    }
    auto result = run_child(port->compiler, options, 1024 * 1024, std::chrono::seconds(60));
    if (result.status)
        return tool::failure(result.error.empty() ? result.output : result.error);
    std::string data = "[]";
    if (child->debug) {
        std::ifstream file(sites, std::ios::binary);
        require(bool(file), "cannot read executable source locations");
        data.assign(std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{});
    }
    port->child = std::move(child);
    return tag("prepared", bytes(data));
} catch (const std::exception& e) {
    return tool::failure(e.what());
}

HAP_STD(supervision,Send) try {
    auto port = debug_port(a);
    auto session = port->claim();
    if (has(b, "failed"))
        return b;
    if (has(b, "close")) {
        port->child.reset();
        return outcome("ok");
    }
    require(port->child != nullptr, "no debug session");
    auto& child = *port->child;
    if (has(b, "start")) {
        child.start();
        return outcome("ok");
    }
    const auto bytes = field(b, "packet");
    const auto packet = octet_view(bytes);
    require(child.control && packet.size() == 1, "debug control pipe is unavailable");
    child.send(packet.front());
    return outcome("ok");
} catch (const std::exception& e) {
    return tool::failure(e.what());
}
} // namespace hap::rt::lib
