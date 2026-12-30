#pragma once

#include <cstddef>
#include <istream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hap::inspection {
// The compiler validates every batch from std.dev.analysis or a CLI client.
// A counted root list is followed by (path, text) pairs until a clean EOF.
inline constexpr size_t max_files = 512;
inline constexpr size_t max_path = 32768;
inline constexpr size_t max_text = 8 * 1024 * 1024;
inline constexpr size_t max_request = 4 * max_text;
// Each size line has at most ten digits and a newline. Reserve one
// header for the root count, one per path and two per overlay.
inline constexpr size_t max_encoded = max_request + (1 + 3 * max_files) * 11;

class Budget {
    size_t remaining = max_request;
    size_t files = 0;

  public:
    void file() {
        if (++files > max_files)
            throw std::invalid_argument("too many source snapshot files");
    }
    void field(size_t size, size_t limit) {
        if (size > limit || size > remaining)
            throw std::invalid_argument("source snapshot exceeds the size limit");
        remaining -= size;
    }
};

inline void check_path(std::string_view value) {
    if (value.empty() || value.find('\0') != value.npos)
        throw std::invalid_argument("invalid source snapshot path");
}
inline void check_roots(size_t n) {
    if (!n || n > max_files)
        throw std::invalid_argument("invalid number of source roots");
}

struct Overlay {
    std::string path, text;
};

class Reader {
    std::istream& in;
    Budget budget;
    size_t number(size_t limit) {
        // Bound the header itself and check the size before allocating.
        size_t value = 0;
        for (size_t digits = 0; digits <= 10; ++digits) {
            const auto c = in.get();
            if (digits && c == '\n')
                return value;
            if (c < '0' || c > '9')
                break;
            const auto digit = size_t(c - '0');
            if (value > limit / 10 || (value == limit / 10 && digit > limit % 10))
                break;
            value = value * 10 + digit;
        }
        throw std::invalid_argument("invalid source snapshot size");
    }
    std::string field(size_t limit) {
        auto n = number(limit);
        budget.field(n, limit);
        std::string value(n, '\0');
        if (!in.read(value.data(), static_cast<std::streamsize>(n)))
            throw std::invalid_argument("incomplete source snapshot body");
        return value;
    }

  public:
    explicit Reader(std::istream& input) : in(input) {}
    size_t roots() {
        const auto n = number(max_files);
        check_roots(n);
        return n;
    }
    std::string path() {
        auto result = field(max_path);
        check_path(result);
        return result;
    }
    std::optional<Overlay> document() {
        if (in.peek() == std::char_traits<char>::eof()) {
            if (!in.eof() || in.bad())
                throw std::runtime_error("cannot read source snapshot");
            return std::nullopt;
        }
        budget.file();
        return Overlay{path(), field(max_text)};
    }
};
} // namespace hap::inspection
