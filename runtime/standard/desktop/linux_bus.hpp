#pragma once
#include <cstdint>
#include <dlfcn.h>

// Both system file pickers and accessibility use a local desktop bus.
// Resolve its C ABI on demand, leaving applications without a desktop
// independent of the session daemon and its libraries.
namespace hap::rt::lib::ui::display::linux_bus {
struct Bus;
struct Message;
struct Slot;
struct Error;
using Handler = int (*)(Message*, void*, Error*);
struct Connection {
    void* lib = dlopen("libsystemd.so.0", RTLD_LOCAL | RTLD_NOW);
    bool available = !!lib;
    template <class T> T load(const char* name) {
        auto address = lib ? dlsym(lib, name) : nullptr;
        available = available && address;
        return reinterpret_cast<T>(address);
    }
#define BUS(name, type, ...) type (*name)(__VA_ARGS__) = load<decltype(name)>("sd_bus_" #name)
    BUS(open_user, int, Bus**);
    BUS(flush_close_unref, Bus*, Bus*);
    BUS(match_signal, int, Bus*, Slot**, const char*, const char*, const char*, const char*, Handler, void*);
    BUS(call_method, int, Bus*, const char*, const char*, const char*, const char*, Error*, Message**,
        const char*, ...);
    BUS(process, int, Bus*, Message**);
    BUS(wait, int, Bus*, uint64_t);
    BUS(message_unref, Message*, Message*);
    BUS(message_get_path, const char*, Message*);
    BUS(message_get_sender, const char*, Message*);
    BUS(message_read, int, Message*, const char*, ...);
    BUS(message_skip, int, Message*, const char*);
    BUS(message_enter_container, int, Message*, char, const char*);
    BUS(message_exit_container, int, Message*);
#undef BUS
    Bus* bus = nullptr;
    Message* reply = nullptr;
    Connection() = default;
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    ~Connection() {
        if (reply)
            message_unref(reply);
        if (bus)
            flush_close_unref(bus);
        if (lib)
            dlclose(lib);
    }
};
} // namespace hap::rt::lib::ui::display::linux_bus
