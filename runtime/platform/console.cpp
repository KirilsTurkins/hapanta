#include "core/algorithm.hpp"
#include "core/immediate.hpp"
#include "platform/process.hpp"
#include "common/launch_io.hpp"

#include <cstdio>
#include <string_view>

namespace hap::rt {
namespace {
// Keep a complete logical line together across concurrent callers.
// The CRT owns text-mode translation and buffering. All accesses to
// the unlocked routines below take place under that stream's lock.
class LineLock {
    std::FILE* file;

  public:
    explicit LineLock(std::FILE* stream) : file(stream) {
#ifdef _WIN32
        _lock_file(file);
#else
        flockfile(file);
#endif
    }
    LineLock(const LineLock&) = delete;
    LineLock& operator=(const LineLock&) = delete;
    ~LineLock() {
#ifdef _WIN32
        _unlock_file(file);
#else
        funlockfile(file);
#endif
    }
};

void write_line(std::string_view value) {
    auto* out = stdout;
    LineLock lock(out);
#ifdef _WIN32
    if ((!value.empty() && _fwrite_nolock(value.data(), 1, value.size(), out) != value.size()) ||
        _putc_nolock('\n', out) == EOF || _fflush_nolock(out) != 0)
#elif defined(__APPLE__)
    if ((!value.empty() && std::fwrite(value.data(), 1, value.size(), out) != value.size()) ||
        std::putc('\n', out) == EOF || std::fflush(out) != 0)
#else
    if ((!value.empty() && fwrite_unlocked(value.data(), 1, value.size(), out) != value.size()) ||
        putc_unlocked('\n', out) == EOF || fflush_unlocked(out) != 0)
#endif
        throw std::runtime_error("console write failed");
}

std::string read_line() {
    // Preserve the prompt flush before waiting on a different stream.
    std::fflush(stdout);
    auto* in = stdin;
    LineLock lock(in);
    std::string line;
    for (;;) {
#ifdef _WIN32
        const auto c = _getc_nolock(in);
#else
        const auto c = getc_unlocked(in);
#endif
        if (c == '\n')
            return line;
        if (c == EOF) {
            if (line.empty() || std::ferror(in))
                throw std::runtime_error("end of input");
            return line;
        }
        line.push_back(static_cast<char>(c));
    }
}

V read_input(std::string_view name, const V& data) {
    if (name == launch_io::print) {
        if (data.kind == Kind::text && data.scalar() && !data.form)
            write_line(string(data));
        else
            write_line(show(data));
        return unit();
    }
    if (data.kind != Kind::unit || !data.scalar())
        throw std::invalid_argument("expected ⟨⟩");
    if (name == launch_io::arguments)
        return stored(Kind::text, arguments, vector_shape(arguments.size()));
    return text(read_line());
}
} // namespace
std::string read_text(Site performed) {
    return at(performed, [&] {
        check_effect();
        return read_line();
    });
}
void print_text(std::string_view value, Site performed) {
    at(performed, [&] {
        check_effect();
        write_line(value);
    });
}
// Immediate requests keep the two fault sites of construction and
// performance without allocating a delayed operation or copying its input.
HAP_ENTRY P hp_io_now(Site name, P arg, Site call, Site performed) {
    if (arg->form)
        fault(call, "cannot issue a request on a form");
    return result(performed, [&] {
        check_effect();
        return read_input(name, *arg);
    });
}
HAP_ENTRY P hp_io(P, P arg, const char* name, Site site) {
    return result(site, [&] {
        if (arg->form)
            throw std::invalid_argument("cannot issue a request on a form");
        auto fn = std::make_shared<Callable>();
        fn->operation = [name, data = *arg](P, P, Site s) {
            return at(s, [&] {
                check_effect();
                return read_input(name, data);
            });
        };
        return stored(Kind::request, std::move(fn));
    });
}

} // namespace hap::rt
