#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include "server.hpp"
#include "../controller/ticket_controller.hpp"
#include "../controller/watch_controller.hpp"
#include <array>
#include <future>
#include <iostream>
#include <mutex>
#include <stdexcept>

namespace desk {
namespace {
class Winsock {
  public:
    Winsock() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data))
            throw std::runtime_error("Winsock startup failed");
    }
    Winsock(const Winsock&) = delete;
    Winsock& operator=(const Winsock&) = delete;
    ~Winsock() {
        WSACleanup();
    }
};

struct Socket {
    SOCKET value;
    explicit Socket(SOCKET s) : value(s) {
        if (s == INVALID_SOCKET)
            throw std::runtime_error("opening socket");
    }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    ~Socket() {
        closesocket(value);
    }
};

void require(bool valid) {
    if (!valid)
        throw std::runtime_error("invalid HTTP framing");
}

bool readRequest(SOCKET client, Request& req) {
    std::array<char, 8192> block;
    std::string data;
    std::size_t separator = std::string::npos;
    while (separator == std::string::npos) {
        int n = recv(client, block.data(), static_cast<int>(block.size() - data.size()), 0);
        if (!n && data.empty())
            return false;
        require(n > 0);
        data.append(block.data(), n);
        separator = data.find("\r\n\r\n");
        require(separator != std::string::npos || data.size() < block.size());
    }
    auto size = req.parseHead(data.substr(0, separator + 2));
    req.body = data.substr(separator + 4);
    require(req.body.size() <= size);
    while (req.body.size() < size) {
        int n = recv(client, block.data(), static_cast<int>(size - req.body.size()), 0);
        require(n > 0);
        req.body.append(block.data(), n);
    }
    return true;
}
void sendAll(SOCKET client, std::string_view data) {
    while (!data.empty()) {
        int n = send(client, data.data(), static_cast<int>(data.size()), 0);
        if (n <= 0)
            throw std::runtime_error("socket write failed");
        data.remove_prefix(n);
    }
}
Response dispatch(const Request& req, TicketController& tickets, WatchController& watches,
                  std::mutex& database) {
    try {
        if (!req.accept.empty() && req.accept != "*/*" && req.accept != "application/json" &&
            req.accept != "application/xml")
            throw Failure::unacceptable;
        if (req.path.starts_with("/v1/watches/"))
            return watches.handle(req);
        std::lock_guard lock(database);
        return tickets.handle(req);
    } catch (Failure error) {
        return Response::failure(error);
    }
}

void connection(const Socket& peer, TicketController& tickets, const Tokens& tokens, std::mutex& database,
                std::size_t watchLimit) {
    BOOL yes = TRUE;
    if (setsockopt(peer.value, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&yes), sizeof yes))
        throw std::runtime_error("TCP_NODELAY failed");
    WatchController watches(tokens, watchLimit);
    for (;;) {
        Request req;
        if (!readRequest(peer.value, req))
            return;
        sendAll(peer.value,
                dispatch(req, tickets, watches, database).encode(req.accept == "application/xml"));
    }
}
} // namespace

int serve(TicketController& tickets, const Tokens& tokens, std::size_t watchLimit) {
    Winsock startup;
    Socket listener(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof local;
    auto address = reinterpret_cast<sockaddr*>(&local);
    if (bind(listener.value, address, len) || listen(listener.value, 2) ||
        getsockname(listener.value, address, &len))
        throw std::runtime_error("listener failed");
    std::cerr << "READY " << ntohs(local.sin_port) << std::endl;
    Socket first(accept(listener.value, nullptr, nullptr));
    Socket second(accept(listener.value, nullptr, nullptr));
    std::mutex database;
    auto worker =
        std::async(std::launch::async, [&] { connection(first, tickets, tokens, database, watchLimit); });
    connection(second, tickets, tokens, database, watchLimit);
    worker.get();
    return 0;
}
} // namespace desk
