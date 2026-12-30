#pragma once
#include "standard/storage/db.hpp"
#include "standard/network/network.hpp"
#include "standard/security/security.hpp"

#include <charconv>

namespace hap::rt::lib::db::pg {
inline void expect(bool ok, const char* why = "protocolError") {
    if (!ok)
        throw Error(why);
}
using View = std::string_view;
constexpr size_t maximum = (64u << 20) + 65536;
struct Fields {
    View data;
    View take(size_t n) {
        expect(n <= data.size());
        auto part = data.substr(0, n);
        data.remove_prefix(n);
        return part;
    }
    char byte() {
        return take(1).front();
    }
    uint16_t u16() {
        auto a = static_cast<uint8_t>(byte());
        return static_cast<uint16_t>((uint16_t(a) << 8) | static_cast<uint8_t>(byte()));
    }
    uint32_t u32() {
        auto upper = uint32_t(u16()) << 16;
        return upper | u16();
    }
    View text() {
        auto n = data.find('\0');
        expect(n != data.npos);
        return take(n + 1).substr(0, n);
    }
    void end() const {
        expect(data.empty());
    }
};
struct Packet {
    std::string data;
    void byte(char c) {
        data += c;
    }
    void u16(uint16_t n) {
        byte(static_cast<char>(n >> 8));
        byte(static_cast<char>(n));
    }
    void u32(uint32_t n) {
        u16(static_cast<uint16_t>(n >> 16));
        u16(static_cast<uint16_t>(n));
    }
    void text(View s) {
        expect(s.find('\0') == s.npos, "bindingFailed");
        data += s;
        data += '\0';
    }
    void sized(View s) {
        expect(s.size() < maximum && data.size() + s.size() < maximum, "limit");
        u32(static_cast<uint32_t>(s.size()));
        data += s;
    }
    void message(char code, View body = {}) {
        expect(body.size() < maximum && data.size() + body.size() < maximum, "limit");
        if (code)
            byte(code);
        u32(static_cast<uint32_t>(body.size() + 4));
        data += body;
    }
};
struct Frame {
    char type;
    std::string body;
};
struct Wire {
    net::Link link;
    std::string input;
    size_t pos = 0;
    void send(const Packet& packet);
    Frame receive(size_t limit = maximum);
    std::string read(size_t n);
};
struct Profile {
    std::string user, database, trust, credential;
    bool local = false;
    net::Endpoint host;
    explicit Profile(std::string service);
    std::shared_ptr<Secret> password() const;
};
void authenticate(Wire& wire, const Profile& profile);
void backup(Engine& source, const std::string& path);
void restore(Engine& destination, SnapshotSource& source, const Schema& schema);
} // namespace hap::rt::lib::db::pg
