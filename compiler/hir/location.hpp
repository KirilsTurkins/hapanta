#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hap {
namespace hir {
// One-based, dense, deterministic within a program. Zero is reserved for
// diagnostics that do not refer to an application operation.
struct SiteId {
    uint32_t value{};
    bool operator==(const SiteId&) const = default;
};
} // namespace hir

// Positions in the compiler are one based. A range ends immediately
// after its last token. An end position shares its start's file.
struct Position {
    unsigned line = 1;
    unsigned column = 1;
    unsigned utf16_column = 1;
};

struct Span {
    std::string file;
    unsigned line = 1;
    unsigned column = 1;
    unsigned utf16_column = 1;
    hir::SiteId site;
    Position position() const {
        return {line, column, utf16_column};
    }
    Span with_position(Position p) const {
        return {file, p.line, p.column, p.utf16_column, site};
    }
    std::string location() const;
};

struct Diagnostic : std::runtime_error {
    Span where;
    std::string message;
    Diagnostic(const Span& pos, const std::string& message)
        : std::runtime_error(pos.location() + ": " + message), where(pos), message(message) {}
};

[[noreturn]] inline void fail(const Span& pos, const std::string& message) {
    throw Diagnostic(pos, message);
}

struct Rune {
    char32_t cp;
    size_t bytes;
};

Rune scalar(std::string_view text, const Span& at);
bool verb_name(std::string_view text, const Span& at);
} // namespace hap
