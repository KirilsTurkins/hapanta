#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace hap::artifact {
using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;
using Digest = std::array<uint8_t, 32>;
inline constexpr size_t maximum = 256 * 1024 * 1024;

View resource(uint16_t id);
Digest sha256(View bytes);
inline std::string hex(const Digest& digest) {
    constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(digest.size() * 2);
    for (auto b : digest) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 15]);
    }
    return out;
}
Bytes read(const std::filesystem::path&, size_t limit = maximum);
// Exclusive creation inside a private staging directory. Its owner
// must wait for success before reading the file and clean up on abort.
void stage(const std::filesystem::path&, View);
// Commit a public artifact by renaming a complete staged file.
void publish(const std::filesystem::path&, View, bool replace = true);
inline View view(std::string_view input) {
    return {reinterpret_cast<const uint8_t*>(input.data()), input.size()};
}

inline uint32_t narrow(size_t n) {
    if (n > UINT32_MAX)
        throw std::invalid_argument("artifact exceeds format limit");
    return static_cast<uint32_t>(n);
}

class Writer {
    Bytes bytes_;
    void reserve(size_t n) const {
        if (n > maximum - bytes_.size())
            throw std::invalid_argument("artifact exceeds 256 MiB");
    }

  public:
    View data() const {
        return bytes_;
    }
    Bytes take() {
        return std::move(bytes_);
    }
    void octet(uint8_t n) {
        reserve(1);
        bytes_.push_back(n);
    }
    void u32(uint32_t n) {
        for (auto i : {0, 8, 16, 24})
            octet(static_cast<uint8_t>(n >> i));
    }
    void u64(uint64_t n) {
        u32(static_cast<uint32_t>(n));
        u32(static_cast<uint32_t>(n >> 32));
    }
    void raw(View v) {
        reserve(v.size());
        bytes_.insert(bytes_.end(), v.begin(), v.end());
    }
    void blob(View v) {
        u32(narrow(v.size()));
        raw(v);
    }
    void text(std::string_view v) {
        blob(view(v));
    }
};

class Reader {
    View rest;

  public:
    explicit Reader(View input) : rest(input) {}
    size_t remaining() const {
        return rest.size();
    }
    void finish() const {
        if (!rest.empty())
            throw std::invalid_argument("unexpected trailing artifact bytes");
    }
    View raw(size_t n) {
        if (n > rest.size())
            throw std::invalid_argument("truncated artifact");
        auto result = rest.first(n);
        rest = rest.subspan(n);
        return result;
    }
    uint8_t octet() {
        return raw(1).front();
    }
    uint32_t u32() {
        const auto v = raw(4);
        return uint32_t(v[0]) | (uint32_t(v[1]) << 8) | (uint32_t(v[2]) << 16) | (uint32_t(v[3]) << 24);
    }
    uint64_t u64() {
        const auto lo = u32();
        return lo | (uint64_t(u32()) << 32);
    }
    uint32_t count(size_t limit, size_t minimum = 1) {
        const auto n = u32();
        if (n > limit || n > remaining() / minimum)
            throw std::invalid_argument("artifact count or size outside limits");
        return n;
    }
    View blob(size_t limit = maximum) {
        return raw(count(limit));
    }
    std::string text(size_t limit = 1024) {
        const auto bytes = blob(limit);
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }
    Digest digest() {
        Digest result{};
        auto bytes = raw(result.size());
        std::ranges::copy(bytes, result.begin());
        return result;
    }
};
} // namespace hap::artifact
