#pragma once
#include "platform/posix/tls/wire.hpp"

namespace hap::rt::lib::net::tls::der {
inline void validate(bool valid) {
    check(valid, "certificateRejected");
}
struct Item {
    unsigned tag;
    View raw, body;
};
struct Reader {
    View data;
    bool has(unsigned tag) const {
        return !data.empty() && static_cast<uint8_t>(data.front()) == tag;
    }
    void end() const {
        validate(data.empty());
    }
    Item next() {
        validate(data.size() >= 2);
        auto tag = static_cast<uint8_t>(data[0]);
        validate(tag != 0 && (tag & 31) != 31);
        auto b = static_cast<uint8_t>(data[1]);
        size_t length = b, start = 2;
        if (b & 128) {
            unsigned width = b & 127;
            validate(width >= 1 && width <= 3 && data.size() >= 2 + width && data[2] != 0);
            start += width;
            length = 0;
            for (size_t i = 2; i < start; ++i)
                length = (length << 8) | static_cast<uint8_t>(data[i]);
            validate(length >= 128);
        }
        validate(length <= data.size() - start);
        Item out{tag, data.substr(0, length + start), data.substr(start, length)};
        data.remove_prefix(start + length);
        return out;
    }
    View expect(unsigned tag) {
        auto item = next();
        validate(item.tag == tag);
        return item.body;
    }
    Reader sequence() {
        return {expect(48)};
    }
    View magnitude(size_t max) {
        auto value = expect(2);
        validate(!value.empty() && static_cast<uint8_t>(value.front()) < 128);
        if (value.front() == 0) {
            validate(value.size() > 1 && static_cast<uint8_t>(value[1]) >= 128);
            value.remove_prefix(1);
        }
        validate(value.size() <= max);
        return value;
    }
    View bits() {
        auto value = expect(3);
        validate(!value.empty() && value[0] == 0);
        return value.substr(1);
    }
    bool boolean() {
        auto value = expect(1);
        validate(value.size() == 1 && (value[0] == 0 || static_cast<uint8_t>(value[0]) == 255));
        return value[0] != 0;
    }
};
inline View only(unsigned tag, View bytes) {
    Reader reader{bytes};
    auto value = reader.expect(tag);
    reader.end();
    return value;
}
inline std::string item(unsigned tag, View body) {
    auto out = byte(tag);
    if (body.size() < 128)
        out += byte(static_cast<unsigned>(body.size()));
    else {
        unsigned width = body.size() <= 255 ? 1 : body.size() <= 65535 ? 2 : 3;
        out += byte(128 | width) + number(body.size(), width);
    }
    out += body;
    return out;
}
inline std::string sequence(View body) {
    return item(48, body);
}
inline std::string oid(View body) {
    return item(6, body);
}
inline std::string bits(View body) {
    return item(3, std::string(1, 0).append(body));
}
inline std::string positive(View bytes) {
    while (!bytes.empty() && bytes[0] == 0)
        bytes.remove_prefix(1);
    if (bytes.empty() || static_cast<uint8_t>(bytes[0]) >= 128)
        return item(2, std::string(1, 0).append(bytes));
    return item(2, bytes);
}
inline std::string signature(View raw) {
    validate(raw.size() == 64);
    return sequence(positive(raw.substr(0, 32)) + positive(raw.substr(32)));
}
inline std::string coordinates(View signature, size_t width) {
    Reader r{only(48, signature)};
    auto x = r.magnitude(width), y = r.magnitude(width);
    r.end();
    std::string out(2 * width, 0);
    out.replace(width - x.size(), x.size(), x);
    out.replace(out.size() - y.size(), y.size(), y);
    return out;
}
} // namespace hap::rt::lib::net::tls::der
