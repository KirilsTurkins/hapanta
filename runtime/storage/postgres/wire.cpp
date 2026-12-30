#include "storage/postgres/wire.hpp"
#include "storage/file.hpp"
#include "standard/security/crypto.hpp"
#include <cstdlib>
#include "standard/data/unicode.hpp"

#include <filesystem>
#include <fstream>

namespace hap::rt::lib::db::pg {
namespace {
View trimmed(View value) {
    auto first = value.find_first_not_of(" \r\t");
    if (first == value.npos)
        return {};
    return value.substr(first, value.find_last_not_of(" \r\t") - first + 1);
}
net::Settings service_file(const std::string& name) {
#ifdef _WIN32
    wchar_t path[32768];
    auto length = GetEnvironmentVariableW(L"PGSERVICEFILE", path, 32768);
    expect(length && length < 32768, "missingProfile");
    std::filesystem::path file(path);
#else
    const char* profile = std::getenv("PGSERVICEFILE");
    expect(profile && *profile && std::strlen(profile) < 32768, "missingProfile");
    std::filesystem::path file(profile);
#endif
    expect(file.is_absolute(), "invalidProfile");
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    expect(input && input.tellg() > 0 && input.tellg() <= (1 << 20), "invalidProfile");
    input.seekg(0);
    net::Settings settings;
    bool active = false, matched = false;
    for (std::string line; std::getline(input, line);) {
        auto s = trimmed(line);
        if (s.empty() || s.starts_with('#') || s.starts_with(';'))
            continue;
        if (s.starts_with('[')) {
            active = s == "[" + name + "]";
            expect(!active || !matched, "invalidProfile");
            matched = matched || active;
        } else if (active) {
            auto sep = s.find('=');
            expect(sep != s.npos && s.find('\0') == s.npos && invalid_utf8(s) == s.npos, "invalidProfile");
            auto key = trimmed(s.substr(0, sep)), value = trimmed(s.substr(sep + 1));
            expect((key == "host" || key == "port" || key == "user" || key == "dbname" || key == "sslmode" ||
                    key == "sslrootcert") &&
                       !value.empty() && settings.emplace(key, value).second,
                   "invalidProfile");
        }
    }
    expect(input.eof() && matched, "missingProfile");
    return settings;
}
} // namespace
Profile::Profile(std::string service) {
    expect(service.starts_with("pg:"), "invalidProfile");
    service.erase(0, 3);
    local = service.starts_with("local:");
    if (local)
        service.erase(0, 6);
    expect(!service.empty() && service.size() <= 100 &&
               service.find_first_not_of(
                   "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-") == service.npos,
           "invalidProfile");
    auto settings = service_file(service);
    auto address = settings["host"];
    expect(!address.empty(), "invalidProfile");
    if (address.find(':') != address.npos && !address.starts_with('['))
        address = "[" + address + "]";
    if (settings.contains("port"))
        address += ":" + settings["port"];
    host = net::endpoint(address, 5432);
    user = settings["user"];
    database = settings["dbname"];
    expect(!user.empty() && user.size() <= 63 && !database.empty() && database.size() <= 63,
           "invalidProfile");
    if (local) {
        expect((host.host == "127.0.0.1" || host.host == "::1") && !settings.contains("sslrootcert") &&
                   (!settings.contains("sslmode") || settings["sslmode"] == "disable"),
               "invalidProfile");
    } else {
        expect(!settings.contains("sslmode") || settings["sslmode"] == "verify-full", "invalidProfile");
        trust = settings["sslrootcert"];
        expect(trust.empty() || local::io::path(trust).is_absolute(), "invalidProfile");
    }
    credential = "Hapanta/postgres/" + service;
}
std::shared_ptr<Secret> Profile::password() const {
    // Limit environment credentials to an explicit loopback service.
    // Other profiles are bound to one host credential target.
    std::shared_ptr<Secret> secret;
    if (local) {
#ifdef _WIN32
        struct Text {
            wchar_t value[4096]{};
            ~Text() {
                crypto::erase(value, sizeof(value));
            }
        } contents;
        auto n = GetEnvironmentVariableW(L"PGPASSWORD", contents.value, 4096);
        if (n && n < 4096) {
            secret = std::make_shared<Secret>();
            for (size_t i = 0; i < n; ++i) {
                expect(contents.value[i] >= 32 && contents.value[i] < 127, "unsupportedCredential");
                secret->data.push_back(static_cast<unsigned char>(contents.value[i]));
            }
        }
#else
        if (auto* value = std::getenv("PGPASSWORD"); value && *value) {
            auto n = std::strlen(value);
            expect(n < 4096, "unsupportedCredential");
            secret = std::make_shared<Secret>();
            secret->data.assign(value, value + n);
        }
#endif
    }
    if (!secret)
        secret = lib::credential(credential);
    expect(secret && !secret->data.empty(), "missingCredential");
    auto& data = secret->data;
#ifdef _WIN32
    if (data.size() >= 2 && !data[1] && data.size() % 2 == 0) {
        for (size_t i = 0; i < data.size() / 2; ++i) {
            expect(!data[i * 2 + 1], "unsupportedCredential");
            data[i] = data[i * 2];
        }
        crypto::erase(data.data() + data.size() / 2, data.size() / 2);
        data.resize(data.size() / 2);
    }
#endif
    // Generated printable service passwords need no locale-dependent
    // preparation. Do not silently transform a different credential.
    for (auto c : data)
        expect(c >= 32 && c < 127, "unsupportedCredential");
    return secret;
}
std::string Wire::read(size_t n) {
    expect(n <= maximum, "limit");
    std::string out;
    out.reserve(n);
    while (out.size() < n) {
        if (input.size() == pos) {
            context.poll();
            input = link->read(32768);
            pos = 0;
            expect(!input.empty(), "unavailable");
        }
        auto count = std::min(n - out.size(), input.size() - pos);
        out.append(input, pos, count);
        pos += count;
    }
    return out;
}
Frame Wire::receive(size_t limit) {
    for (;;) {
        auto header = read(5);
        Fields fields{header};
        char type = fields.byte();
        auto size = fields.u32();
        expect(size >= 4 && size - 4 <= limit);
        auto body = read(size - 4);
        if (type != 'N' && type != 'S' && type != 'A' && type != 'K')
            return {type, std::move(body)};
    }
}
void Wire::send(const Packet& packet) {
    link->write(packet.data);
}
} // namespace hap::rt::lib::db::pg
