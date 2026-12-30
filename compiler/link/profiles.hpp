#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace hap::linker::profile {
// Independent Windows dependencies are attached to their individual
// native operations. A process using local storage need not link a socket
// library, nor does a desktop app acquire video capture by opening a view.
enum Group : uint32_t {
    general = 1u,
    devices = 2u,
    user = 4u,
    type = 8u,
    protocols = 16u,
    icmp = 32u,
    quic = 64u,
    av = 128u,
    gui = 256u,
    shell = 512u,
    audio = 1024u,
    deployment = 2048u,
    security = 4096u,
    streams = 8192u,
    filesystem = 16384u,
    local = general | security | filesystem,
    net = protocols | streams,
    system = local | devices | user | net | icmp | quic | shell,
    all = system | type | av | gui | audio | deployment
};

struct Profile {
    std::string_view name;
    bool window;
    uint32_t providers;
};

inline constexpr Profile profiles[]{
#define HAP_SUPPORT(name, window, groups) {#name, window != 0, groups},
#include "common/support/profiles.def"
#undef HAP_SUPPORT
};

// First fit is part of the packing contract. A new small profile placed
// after a broader one would silently become unreachable.
consteval bool valid_inventory() {
    bool fallback[2]{};
    for (size_t i = 0; i < std::size(profiles); ++i) {
        const auto& current = profiles[i];
        if (current.name.empty() || (current.providers & ~all))
            return false;
        for (size_t j = 0; j < i; ++j) {
            const auto& prior = profiles[j];
            if (prior.name == current.name ||
                (prior.window == current.window && !(current.providers & ~prior.providers)))
                return false;
        }
        if (current.providers == all)
            fallback[current.window] = true;
    }
    return fallback[0] && fallback[1];
}
static_assert(valid_inventory(), "unreachable or incomplete support inventory");

inline const Profile& descriptor(std::string_view name) {
    const auto it = std::ranges::find(profiles, name, &Profile::name);
    if (it == std::end(profiles))
        throw std::invalid_argument("unknown native support profile");
    return *it;
}

inline bool among(std::string_view value, std::initializer_list<std::string_view> names) {
    return std::ranges::find(names, value) != names.end();
}
inline uint32_t requirements(std::string_view symbol) {
    if (symbol.starts_with("hp_grant_")) {
        const auto role = symbol.substr(9);
        if (role == "files")
            return filesystem;
        if (role == "entropy")
            return security;
        if (role == "deploy")
            return deployment;
        if (among(role, {"argv", "clock", "timer", "stdin", "stdout", "terminal", "sink", "source",
                         "lifecycle", "logger", "env"}))
            return 0;
        if (among(role, {"network", "secure"}))
            return streams;
        if (role.starts_with("pg_") ||
            among(role, {"resolver", "server", "client", "gateway", "exchange", "identity"}))
            return net;
        if (among(role, {"picker", "clipboard", "window"}))
            return gui;
        if (among(role, {"screen", "microphone", "speakers", "camera"}))
            return av;
        return local;
    }

    // Ordinary helpers (including all narrow, wide and scalar paths)
    // are always present. An unrecognized provider is never dropped.
    // A byte-pair specialization and its ordinary provider have the same
    // capability requirements. Keep both together regardless of lowering.
    if (symbol.starts_with("hp_pair_"))
        symbol.remove_prefix(8);
    else if (symbol.starts_with("hp_std_"))
        symbol.remove_prefix(7);
    else
        return 0;
    const auto group = symbol.substr(0, symbol.find('_'));
    // Keep AMSI and the user PATH notification out of local storage images.
    if (group == "deployment")
        return deployment;
    if (group == "crypto" || group == "entropy")
        return security;
    if (among(group, {"disk", "input", "output"}))
        return filesystem;
    if (among(group, {"app", "clock", "lifetime", "log", "osenvironment", "process", "scope", "terminal"}))
        return 0;
    if (symbol == "machine_Devices")
        return gui;
    if (symbol == "machine_Usb")
        return devices;
    if (symbol == "machine_Folders")
        return shell;
    if (symbol == "machine_Identity")
        return user;
    if (among(symbol, {"transport_Borrow", "transport_Datagram", "transport_Peer"}))
        return streams;
    if (symbol == "transport_Echo")
        return icmp;
    if (symbol == "transport_Quic")
        return quic;
    if (among(group, {"auth", "channel", "dtls", "listener", "net", "server", "test",
                      "transport"}) ||
        symbol == "fixture_Web")
        return net;
    if (group == "opus")
        return audio;
    if (group == "typeface")
        return type;
    if (among(group, {"desktop", "window"}) || symbol == "fixture_Window")
        return gui;
    if (among(group, {"capture", "sound", "av"}))
        return av;
    return local;
}

inline bool eligible(std::string_view name, const Profile& selected) {
    return (requirements(name) & ~selected.providers) == 0;
}
} // namespace hap::linker::profile
