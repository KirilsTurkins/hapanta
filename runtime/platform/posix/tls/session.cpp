#include "platform/posix/tls/session.hpp"
#include <set>
#include <utility>

namespace hap::rt::lib::net::tls {
Key Session::establish(const Identity* identity, const Trust* trust, View protocol) {
    check(identity != nullptr || trust != nullptr, "tlsCredentials");
    accepting = identity != nullptr;
    try {
        auto key = accepting ? server(*this, *identity, protocol) : client(*this, *trust, protocol);
        boundary();
        ready = true;
        return key;
    } catch (const Error& error) {
        broken = true;
        // An unsuccessful handshake never exposes the transport or any
        // application data, even if a callback catches the provider error.
        try {
            transmit(21, byte(2) + byte(error.kind == "certificateRejected"                ? 42
                                        : error.kind == "tlsProtocol" && !protocol.empty() ? 120
                                                                                           : 40));
        } catch (const Error&) {
        }
        if (error.kind == "tlsProtocol" && accepting)
            throw Error("tlsFailed");
        throw;
    }
}

void Session::update(bool request) {
    transmit(22, message(24, byte(request)));
    outgoing.update();
}
void Session::post_handshake() {
    // No resumption or early data. Validate the structure and discard
    // tickets without saving any persistent or replayable state.
    for (;;) {
        auto bytes = frame();
        if (bytes.empty())
            return;
        Cursor item{bytes};
        auto type = item.get();
        Cursor body{item.vector(3)};
        item.end();
        if (type == 4 && !accepting) {
            body.read(4);
            body.read(4);
            body.vector(1);
            check(!body.vector().empty());
            Cursor extensions{body.vector()};
            body.end();
            std::set<unsigned> seen;
            while (!extensions.empty()) {
                auto id = extensions.read();
                check(seen.size() < 128 && seen.insert(id).second);
                auto data = extensions.vector();
                if (id == 42)
                    check(data.size() == 4);
            }
        } else {
            check(type == 24);
            auto request = body.get();
            check(request <= 1);
            body.end();
            boundary();
            incoming.update();
            if (request) {
                std::lock_guard lock(output);
                if (!flushed)
                    update(false);
            }
        }
    }
}

std::string Session::read(size_t limit) {
    std::unique_lock lock(input, std::try_to_lock);
    require(lock.owns_lock() && limit, "a TLS session accepts one reader at a time");
    check(ready && !broken, "tlsFailed");
    try {
        size_t controls = 0;
        while (plain.empty() && !closed) {
            check(++controls <= 2048, "tlsLimit");
            auto record = packet();
            if (record.type == 22) {
                check(!record.bytes.empty());
                handshakes += record.bytes;
                post_handshake();
                continue;
            }
            boundary();
            if (record.type == 21) {
                check(record.bytes.size() == 2);
                if (record.bytes[1] == 90)
                    continue; // user_canceled may precede close_notify
                check(record.bytes[1] == 0, "tlsFailed");
                closed = true;
            } else {
                check(record.type == 23);
                plain = std::move(record.bytes);
            }
        }
        if (plain.size() <= limit)
            return std::exchange(plain, {});
        auto result = plain.substr(0, limit);
        plain.erase(0, limit);
        return result;
    } catch (...) {
        broken = true;
        throw;
    }
}
void Session::write(View data) {
    std::unique_lock lock(output, std::try_to_lock);
    require(lock.owns_lock() && !flushed, "a TLS session accepts one writer at a time");
    check(ready && !broken, "tlsFailed");
    size_t written = 0;
    try {
        while (!data.empty()) {
            if (outgoing.counter >= (uint64_t{1} << 23))
                update(true);
            auto part = data.substr(0, 1u << 14);
            transmit(23, part);
            written += part.size();
            data.remove_prefix(part.size());
        }
    } catch (const Error&) {
        broken = true;
        throw Error("writeFailed", written);
    } catch (...) {
        broken = true;
        throw;
    }
}
bool Session::connected() {
    std::unique_lock lock(input, std::try_to_lock);
    return ready && !closed && !broken &&
           (!lock.owns_lock() || !plain.empty() || pending.size() > offset || transport->connected());
}
void Session::finish() {
    std::lock_guard lock(output);
    if (flushed)
        return;
    flushed = true;
    if (ready && !broken)
        transmit(21, byte(1) + byte(0));
    transport->finish();
}
} // namespace hap::rt::lib::net::tls
