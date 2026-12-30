#include "platform/posix/socket.hpp"
#include <array>
namespace hap::rt::lib::net::platform {
namespace {
uint16_t checksum(const uint8_t* src, size_t size) {
    uint32_t sum = 0;
    for (size_t i = 0; i < size; i += 2) {
        sum += static_cast<unsigned>(src[i]) << 8;
        if (i + 1 < size)
            sum += src[i + 1];
    }
    while (sum >> 16)
        sum = (sum & 65535) + (sum >> 16);
    return static_cast<uint16_t>(~sum);
}
} // namespace
// Use only the kernel's unprivileged datagram echo service. The grant
// fixes one address. Hosts that disable this service return unavailable.
V ping(const Endpoint& peer, std::string_view data) {
    auto ip = literal(peer.host);
    if (!ip || ip->multicast())
        return outcome("invalidAddress");
    if (data.size() > 1024)
        return outcome("limit");
    bool v4 = ip->family() == AF_INET;
    if (v4) {
        uint32_t address = ntohl(reinterpret_cast<sockaddr_in*>(&ip->raw)->sin_addr.s_addr);
        if (!address || address >= 0xe0000000U)
            return outcome("invalidAddress");
    } else {
        auto& address = reinterpret_cast<sockaddr_in6*>(&ip->raw)->sin6_addr;
        if (IN6_IS_ADDR_UNSPECIFIED(&address) || IN6_IS_ADDR_V4MAPPED(&address))
            return outcome("invalidAddress");
    }
    Socket socket(socket_fd(ip->family(), SOCK_DGRAM, v4 ? int(IPPROTO_ICMP) : int(IPPROTO_ICMPV6)));
    if (::connect(socket.fd, ip->get(), ip->size))
        return tag("unreachable", natural(errno));
    std::array<uint8_t, 1032> packet{};
    packet[0] = v4 ? 8 : 128;
    packet[7] = 1;
    if (!data.empty())
        std::memcpy(packet.data() + 8, data.data(), data.size());
    const size_t size = 8 + data.size();
    if (v4) {
        auto code = checksum(packet.data(), size);
        packet[2] = static_cast<uint8_t>(code >> 8);
        packet[3] = static_cast<uint8_t>(code);
    }
    auto start = Monotonic::now(), due = std::min(context.deadline, start + seconds(5));
    if (::send(socket.fd, packet.data(), size, 0) != static_cast<ssize_t>(size))
        return tag("unreachable", natural(errno));
    std::array<uint8_t, 1152> reply{};
    while (Monotonic::now() < due && socket.poll(POLLIN, due)) {
        auto n = recv(socket.fd, reply.data(), reply.size(), 0);
        if (n < 0 && again())
            continue;
        if (n < 0)
            return tag("unreachable", natural(errno));
        size_t offset = 0;
#ifdef __APPLE__
        if (v4 && n >= 20 && reply[0] >> 4 == 4)
            offset = 4 * (reply[0] & 15);
#endif
        if (static_cast<size_t>(n) != offset + size)
            continue;
        auto* body = reply.data() + offset;
        if (body[0] != (v4 ? 0 : 129) || body[1] || std::memcmp(body + 6, packet.data() + 6, size - 6))
            continue;
        auto elapsed = duration_cast<milliseconds>(Monotonic::now() - start).count();
        return tag("reply", record({{"address", ip->describe()}, {"ms", natural(elapsed)}}));
    }
    return outcome("timeout");
}
} // namespace hap::rt::lib::net::platform
