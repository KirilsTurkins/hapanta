#include "core/debug.hpp"
#include "common/checkpoint.hpp"
#include "common/json_quote.hpp"
#ifdef _WIN32
#include "standard/desktop/windows.hpp"
#else
#include "platform/posix/descriptor.hpp"
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#endif

#include <charconv>
#include <sstream>

namespace hap::rt {
namespace {
#ifdef _WIN32
using lib::NativeHandle;
thread_local NativeHandle commands, events;
#else
thread_local lib::posix::Descriptor commands, events;
#endif

bool send(std::string_view message) {
    while (!message.empty()) {
#ifdef _WIN32
        DWORD sent = 0;
        auto size = static_cast<DWORD>(std::min<size_t>(message.size(), 65536));
        if (!WriteFile(events.value, message.data(), size, &sent, nullptr) || !sent)
            return false;
#else
        auto sent = ::write(events.fd, message.data(), message.size());
        if (sent < 0 && errno == EINTR)
            continue;
        if (sent <= 0)
            return false;
#endif
        message.remove_prefix(static_cast<size_t>(sent));
    }
    return true;
}
void location(std::ostream& out, const DebugFrame& frame) {
    out << "\"file\":";
    quote_json(out, frame.file);
    out << ",\"name\":";
    quote_json(out, frame.name);
    out << ",\"line\":" << frame.line << ",\"column\":" << frame.column << ",\"endLine\":" << frame.end_line
        << ",\"endColumn\":" << frame.end_column << ",\"site\":" << frame.point;
}
std::string clipped(std::string word) {
    if (word.size() <= 480)
        return word;
    size_t last = 480;
    while ((static_cast<unsigned char>(word[last]) & 0xc0) == 0x80)
        --last;
    word.resize(last);
    return word + "…";
}
std::string form_label(const V& value) {
    return std::string(spelling(value.kind)) + describe(value.shape);
}
std::string preview(const V& value) {
    if (value.form)
        return form_label(value);
    if (!value.scalar())
        return form_label(value) + " · " + std::to_string(value.size()) + " cells";
    if (value.kind == Kind::record)
        return "⟨" + std::to_string(value.get<Fields>().size()) + " fields⟩";
    if (value.kind == Kind::box)
        return "⊂ " + form_label(value.get<Cells>().front());
    if (value.kind == Kind::text) {
        std::ostringstream out;
        quote_json(out, clipped(value.get<Strings>().front()));
        return std::move(out).str();
    }
    return clipped(show(value));
}
void variable(std::ostream& out, std::string_view name, const V& value, unsigned depth, size_t& budget);
void fields(std::ostream& out, const Fields& values, unsigned depth, size_t& budget, bool& first) {
    for (auto it = values.begin(); it != values.end() && budget; ++it) {
        if (!std::exchange(first, false))
            out.put(',');
        variable(out, it->first, it->second, depth, budget);
    }
}
void variable(std::ostream& out, std::string_view name, const V& value, unsigned depth, size_t& budget) {
    --budget;
    out << "{\"name\":";
    quote_json(out, name);
    out << ",\"type\":";
    quote_json(out, form_label(value));
    out << ",\"value\":";
    quote_json(out, preview(value));
    out << ",\"children\":[";
    if (depth < 5 && !value.form) {
        if (!value.scalar()) {
            for (size_t i = 0; i < std::min<size_t>(value.size(), 64) && budget; ++i) {
                if (i)
                    out.put(',');
                variable(out, "[" + std::to_string(i) + "]", cell(value, i), depth + 1, budget);
            }
        } else if (budget && value.kind == Kind::box) {
            variable(out, "value", value.get<Cells>().front(), depth + 1, budget);
        } else if (value.kind == Kind::record) {
            bool first = true;
            fields(out, value.get<Fields>(), depth + 1, budget, first);
        }
    }
    out << "]}";
}
bool snapshot() {
    std::ostringstream out;
    out << "{\"kind\":\"snapshot\",\"frames\":[";
    bool first = true;
    // Share the preview budget across frames, including nested values.
    size_t budget = 1600;
    for (auto* frame = DebugFrame::current; frame; frame = frame->caller) {
        if (!frame->file)
            continue;
        if (!std::exchange(first, false))
            out.put(',');
        out.put('{');
        location(out, *frame);
        out << ",\"locals\":[";
        bool empty = true;
        if (frame->locals && frame->locals->kind == Kind::record)
            fields(out, frame->locals->get<Fields>(), 0, budget, empty);
        out << "],\"captures\":[";
        empty = true;
        if (frame->captures && frame->captures->kind == Kind::record) {
            for (const auto& [key, value] : frame->captures->get<Fields>()) {
                if (!budget)
                    break;
                if ((frame->locals && has(*frame->locals, key)) || key.find('.') != key.npos)
                    continue;
                if (!std::exchange(empty, false))
                    out.put(',');
                variable(out, key, value, 0, budget);
            }
        }
        out << "]}";
    }
    out << "]}\n";
    return send(std::move(out).str());
}
bool read_command(char& command) {
#ifdef _WIN32
    DWORD got{};
    return ReadFile(commands.value, &command, 1, &got, nullptr) && got == 1;
#else
    ssize_t got;
    do {
        got = ::read(commands.fd, &command, 1);
    } while (got < 0 && errno == EINTR);
    return got == 1;
#endif
}
#ifdef _WIN32
HANDLE inherited(std::string_view word) {
    uintptr_t number{};
    auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), number);
    if (error != std::errc{} || end != word.data() + word.size())
        return nullptr;
    auto handle = reinterpret_cast<HANDLE>(number);
    return GetFileType(handle) == FILE_TYPE_PIPE ? handle : nullptr;
}
#else
bool debug_pipe(int fd, int mode) {
    struct stat attr{};
    return !fstat(fd, &attr) && S_ISFIFO(attr.st_mode) && (fcntl(fd, F_GETFL) & O_ACCMODE) == mode &&
           fcntl(fd, F_SETFD, FD_CLOEXEC) == 0;
}
#endif
} // namespace
void init_debugger() {
#ifdef _WIN32
    char raw[80]{};
    const auto n = GetEnvironmentVariableA("HAPANTA_DEBUG_PORT", raw, sizeof(raw));
    if (!n || n >= sizeof(raw))
        return;
    SetEnvironmentVariableA("HAPANTA_DEBUG_PORT", nullptr);
    std::string_view handles(raw, n);
    const auto comma = handles.find(',');
    if (comma == handles.npos)
        return;
    auto input = inherited(handles.substr(0, comma));
    auto output = inherited(handles.substr(comma + 1));
    if (!input || !output || input == output)
        return;
    commands = NativeHandle(input);
    events = NativeHandle(output);
#else
    const auto* port = std::getenv("HAPANTA_DEBUG_PORT");
    if (!port)
        return;
    bool expected = std::string_view(port) == "4,3";
    unsetenv("HAPANTA_DEBUG_PORT");
    if (!expected || !debug_pipe(4, O_RDONLY) || !debug_pipe(3, O_WRONLY))
        return;
    commands = lib::posix::Descriptor(4);
    events = lib::posix::Descriptor(3);
#endif
    debug_attached = true;
}

HAP_ENTRY P hp_debug_point(P locals, const char* file, const char* name, uint64_t position, uint64_t limit,
                           uint64_t id) {
    auto* frame = DebugFrame::current;
    if (!debug_attached || !frame)
        return nullptr;
    frame->file = file;
    frame->name = name;
    const auto start = debug::Location::from(position), end = debug::Location::from(limit);
    frame->line = start.line;
    frame->column = start.column;
    frame->end_line = end.line;
    frame->end_column = end.column;
    frame->point = id;
    frame->locals = locals;
    unsigned depth = 0;
    for (auto* scope = frame; scope; scope = scope->caller)
        if (scope->file)
            ++depth;
    std::ostringstream out;
    out << "{\"kind\":\"point\",";
    location(out, *frame);
    out << ",\"depth\":" << depth << "}\n";
    if (send(std::move(out).str())) {
        for (;;) {
            char command{};
            if (!read_command(command))
                break;
            if (command == 'c')
                return nullptr;
            if (command != 'i' || !snapshot())
                break;
        }
    }
    debug_attached = false;
    return nullptr;
}
} // namespace hap::rt
