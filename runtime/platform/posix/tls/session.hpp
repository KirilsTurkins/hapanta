#pragma once
#include "platform/posix/tls/handshake.hpp"
#include <atomic>
#include <mutex>

namespace hap::rt::lib::net::tls {
struct Traffic {
    Key secret, key, iv;
    uint64_t counter = 0;
    size_t width = 0;
    void set(unsigned suite, const Key& next);
    void update();
    Sensitive<12> nonce();
    std::string seal(unsigned type, View body);
    std::string open(View header, View sealed, unsigned& type);
};
struct Packet {
    unsigned type;
    std::string bytes;
};

class Session final : public Channel, public Flight {
    Link transport;
    Traffic incoming, outgoing;
    std::string pending, handshakes, plain;
    size_t offset = 0;
    std::mutex input, output;
    bool accepting = false, ready = false, flushed = false, compat = false;
    std::atomic<bool> closed{false}, broken{false};
    unsigned clear_count = 0;
    void fill(size_t n);
    Packet packet();
    void transmit(unsigned type, View bytes);
    void post_handshake();
    void update(bool request);
    std::string frame();
    void send(View frame) override;
    std::string receive() override;
    void install(bool sending, bool application, unsigned suite, const Key& secret) override;
    void boundary() override;

  public:
    explicit Session(Link link) : transport(std::move(link)) {}
    Key establish(const Identity* identity, const Trust* trust, View protocol);
    std::string read(size_t limit) override;
    void write(View bytes) override;
    void finish() override;
    bool connected() override;
    std::string peer() override {
        return transport->peer();
    }
};
} // namespace hap::rt::lib::net::tls
