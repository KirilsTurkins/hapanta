#pragma once
#include "common/development.hpp"
#include <stdexcept>
#include <string_view>

namespace hap::development::wire {
inline constexpr std::string_view header = "Hapanta localhost 1\n";
inline constexpr size_t limit = 1u << 20;
inline void require(bool ok, const char* why) {
    if (!ok)
        throw std::invalid_argument(why);
}
inline void pair(const std::string& instance, const std::string& code) {
    for (auto part : {std::string_view(instance), std::string_view(code)}) {
        require(part.size() == 32 && part.find_first_not_of("0123456789abcdef") == part.npos,
                "invalid development approval code");
    }
}
inline void validate(const Connection& data) {
    std::string_view host(data.authority);
    require(host.starts_with("localhost:") && host.size() > 10 && host.size() <= 15 &&
                host.substr(10).find_first_not_of("0123456789") == host.npos &&
                std::stoul(data.authority.substr(10)) > 0 && std::stoul(data.authority.substr(10)) <= 65535 &&
                data.certificate.size() > 0 && data.certificate.size() < limit - 128,
            "invalid project connection");
    pair(data.instance, data.instance);
}
inline std::string encode(const Connection& info) {
    validate(info);
    return std::string(header) + info.authority + '\n' + info.instance + '\n' + info.certificate;
}
inline Connection decode(const std::string& data) {
    require(data.size() <= limit && data.starts_with(header), "failed to read the project connection");
    size_t off = header.size();
    auto line = [&] {
        auto end = data.find('\n', off);
        require(end != data.npos, "incomplete project connection");
        auto text = data.substr(off, end - off);
        off = end + 1;
        return text;
    };
    Connection info{line(), line(), data.substr(off)};
    validate(info);
    return info;
}
} // namespace hap::development::wire
