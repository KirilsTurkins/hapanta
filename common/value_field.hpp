#pragma once

#include "common/value_word.hpp"

#include <cstddef>
#include <cstring>
#include <string_view>

namespace hap::rt::transient {
// Seven bytes and their length fit in a word. This is an exact key,
// including embedded zero bytes. Longer names keep the full spelling.
inline constexpr Word full_name = Word{1} << 63;
inline constexpr size_t short_name = sizeof(Word) - 1;
inline Word field_code(std::string_view key) {
    static_assert(std::endian::native == std::endian::little);
    if (key.size() > short_name)
        return full_name | key.size();
    Word code = Word(key.size()) << 56;
    if (!key.empty())
        std::memcpy(&code, key.data(), key.size());
    return code;
}
constexpr size_t field_size(Word code) {
    return code & full_name ? code & ~full_name : code >> 56;
}

// A key produced by enumerating a record points back into this same
// immutable version. The ordinal is in the record's sorted field order.
struct Projection {
    Word owner, value;
    uint32_t ordinal, count;
};
static_assert(sizeof(Projection) == 24 && offsetof(Projection, owner) == 0);

struct Field {
    Word code;
    const char* name;
    Word value;

    Field() = default;
    Field(std::string_view key, Word word) : code(field_code(key)), name(key.data()), value(word) {}
    std::string_view key() const {
        return {name, field_size(code)};
    }
    // A compact constructor carries the code followed by the full name
    // only when it does not fit. Short names borrow the code's own bytes.
    static Field read(const char*& at, Word value) {
        Field result;
        std::memcpy(&result.code, at, sizeof(Word));
        result.name = at;
        at += sizeof(Word);
        if (result.code & full_name) {
            result.name = at;
            at += field_size(result.code);
        }
        result.value = value;
        return result;
    }
};
static_assert(sizeof(Field) == 24 && offsetof(Field, code) == 0 && offsetof(Field, value) == 16);
} // namespace hap::rt::transient
