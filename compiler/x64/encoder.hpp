#pragma once

#include "object/image.hpp"

#include <initializer_list>
#include <limits>
#include <string>

namespace hap::x64 {
class Encoder {
    struct Jump {
        size_t at, to;
        uint8_t code;
        bool targeted = false;
        uint16_t length = 2;
        uint32_t preceding = 0;
        size_t end() const {
            return at + (code ? 6u : 5u);
        }
    };
    std::vector<Jump> jumps;

  protected:
    obj::Image& image;
    obj::Bytes& bytes;
    explicit Encoder(obj::Image& out) : image(out), bytes(out[obj::Area::text].bytes) {}
    void emit(std::initializer_list<uint8_t> v) {
        bytes.insert(bytes.end(), v);
    }
    void byte(unsigned x) {
        bytes.push_back(static_cast<uint8_t>(x));
    }
    void word(uint32_t x) {
        obj::put32(bytes, x);
    }
    void ref(const std::string& symbol) {
        image.reference(obj::Area::text, symbol, obj::Fixup::rel32);
    }
    size_t start(const std::string& name, bool visible = false) {
        if (!jumps.empty())
            throw std::logic_error("unfinished branch layout");
        while (bytes.size() % 32)
            byte(0xcc);
        image.define(name, obj::Area::text, visible, true);
        return bytes.size();
    }
    void transfer(const std::string& name) {
#ifdef __APPLE__
        image.reference(obj::Area::text, name, obj::Fixup::branch32);
#else
        ref(name);
#endif
    }
    void call(const std::string& name) {
        byte(0xe8);
        transfer(name);
    }
    size_t branch(uint8_t condition);
    void resolve(size_t handle, size_t dest);
    void finish();
    void here(size_t at) {
        resolve(at, bytes.size());
    }
    void adjust(unsigned frame, bool allocate) {
        // Probe every new stack page before a single large adjustment.
        // Both probes preserve RAX and all four argument registers.
        if (allocate && frame >= 4096) {
            byte(0xb8);
            word(frame);
#ifdef _WIN32
            call("__chkstk");
#else
            call("hapanta_probe_stack");
#endif
            emit({0x48, 0x29, 0xc4}); // sub rsp,rax
            return;
        }
        const auto mode = static_cast<uint8_t>(allocate ? 0xec : 0xc4);
        if (frame <= 127)
            emit({0x48, 0x83, mode, static_cast<uint8_t>(frame)});
        else {
            emit({0x48, 0x81, mode});
            word(frame);
        }
    }
};
} // namespace hap::x64
