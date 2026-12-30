#include "text/base64.hpp"

#include <array>
#include <cstdint>

namespace hap::rt::encoding {
namespace {
constexpr std::string_view alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr auto codes = [] {
    std::array<unsigned, 256> result{};
    result.fill(64);
    for (unsigned i = 0; i < alphabet.size(); ++i)
        result[alphabet[i]] = i;
    return result;
}();
} // namespace
std::string base64(std::string_view bytes) {
    std::string out;
    out.reserve(4 * ((bytes.size() + 2) / 3));
    auto octet = [&](size_t i) { return static_cast<unsigned char>(bytes[i]); };
    for (size_t i = 0; i < bytes.size(); i += 3) {
        auto n = bytes.size() - i;
        auto a = octet(i), b = n > 1 ? octet(i + 1) : uint8_t{}, c = n > 2 ? octet(i + 2) : uint8_t{};
        out += alphabet[a >> 2];
        out += alphabet[((a & 3) << 4) | (b >> 4)];
        out += n > 1 ? alphabet[((b & 15) << 2) | (c >> 6)] : '=';
        out += n > 2 ? alphabet[c & 63] : '=';
    }
    return out;
}
std::optional<std::string> unbase64(std::string_view text) {
    if (text.size() % 4)
        return {};
    std::string out;
    out.reserve(3 * (text.size() / 4));
    auto digit = [&](size_t i) { return codes[static_cast<unsigned char>(text[i])]; };
    for (size_t i = 0; i < text.size(); i += 4) {
        bool end = i + 4 == text.size();
        bool one = end && text[i + 2] == '=', pad = end && text[i + 3] == '=';
        auto a = digit(i), b = digit(i + 1), c = one ? 0u : digit(i + 2), d = pad ? 0u : digit(i + 3);
        if ((a | b | c | d) >= 64 || (one && (!pad || (b & 15))) || (pad && (c & 3)))
            return {};
        out += static_cast<char>((a << 2) | (b >> 4));
        if (!one)
            out += static_cast<char>((b << 4) | (c >> 2));
        if (!pad)
            out += static_cast<char>((c << 6) | d);
    }
    return out;
}
} // namespace hap::rt::encoding
