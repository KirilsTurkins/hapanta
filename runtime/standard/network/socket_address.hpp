#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <afunix.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif
#include "standard/network/network.hpp"
#include "standard/network/address.hpp"
#include <cstring>

namespace hap::rt::lib::net::platform {
#ifdef _WIN32
using Length = int;
using Handle = SOCKET;
#else
using Length = socklen_t;
using Handle = int;
#endif
struct Address {
    sockaddr_storage raw{};
    Length size = 0;
    sockaddr* get() {
        return reinterpret_cast<sockaddr*>(&raw);
    }
    int family() const {
        return raw.ss_family;
    }
    uint16_t port() const {
        return ntohs(family() == AF_INET ? reinterpret_cast<const sockaddr_in*>(&raw)->sin_port
                                         : reinterpret_cast<const sockaddr_in6*>(&raw)->sin6_port);
    }
    bool multicast() const {
        if (family() == AF_INET)
            return IN_MULTICAST(ntohl(reinterpret_cast<const sockaddr_in*>(&raw)->sin_addr.s_addr));
        return IN6_IS_ADDR_MULTICAST(&reinterpret_cast<const sockaddr_in6*>(&raw)->sin6_addr);
    }
    void port(uint16_t n) {
        if (family() == AF_INET)
            reinterpret_cast<sockaddr_in*>(&raw)->sin_port = htons(n);
        else
            reinterpret_cast<sockaddr_in6*>(&raw)->sin6_port = htons(n);
    }
    V describe() const {
        if (family() == AF_INET) {
            auto& in = reinterpret_cast<const sockaddr_in*>(&raw)->sin_addr;
            return record(
                {{"family", text("ipv4")}, {"bytes", bytes({reinterpret_cast<const char*>(&in), 4})}});
        }
        auto& in = reinterpret_cast<const sockaddr_in6*>(&raw)->sin6_addr;
        return record({{"family", text("ipv6")}, {"bytes", bytes({reinterpret_cast<const char*>(&in), 16})}});
    }
};
inline std::optional<Address> literal(const std::string& host) {
    Address result;
    if (auto v4 = ip::ipv4(host)) {
        auto* addr = reinterpret_cast<sockaddr_in*>(&result.raw);
        std::memcpy(&addr->sin_addr, v4->data(), v4->size());
        result.raw.ss_family = AF_INET;
        result.size = sizeof(sockaddr_in);
    } else if (auto v6 = ip::ipv6(host)) {
        auto* addr = reinterpret_cast<sockaddr_in6*>(&result.raw);
        std::memcpy(&addr->sin6_addr, v6->data(), v6->size());
        result.raw.ss_family = AF_INET6;
        result.size = sizeof(sockaddr_in6);
    } else
        return {};
#ifdef __APPLE__
    result.raw.ss_len = static_cast<uint8_t>(result.size);
#endif
    return result;
}
inline bool dns_name(std::string_view name) {
    if (name.empty() || name.size() > 253 || name.back() == '.')
        return false;
    while (!name.empty()) {
        auto sep = name.find('.');
        auto label = name.substr(0, sep);
        if (!label.size() || label.size() > 63 || label.front() == '-' || label.back() == '-' ||
            label.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != label.npos)
            return false;
        if (sep == name.npos)
            break;
        name.remove_prefix(sep + 1);
    }
    return true;
}

template <typename Item> std::vector<Address> collect(Item* first) {
    std::vector<Address> result;
    for (auto* p = first; p && result.size() < 32; p = p->ai_next) {
        if ((p->ai_family != AF_INET && p->ai_family != AF_INET6) || p->ai_addrlen > sizeof(sockaddr_storage))
            continue;
        Address item;
        item.size = static_cast<Length>(p->ai_addrlen);
        std::memcpy(&item.raw, p->ai_addr, p->ai_addrlen);
        result.push_back(item);
    }
    if (result.empty())
        throw Error("notFound");
    return result;
}

} // namespace hap::rt::lib::net::platform
