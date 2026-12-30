#include "machine/local.hpp"
#include <hapanta/detail/probe.hpp>
#include "host/receipt.hpp"

namespace hap::machine {
LocalMachine::LocalMachine(const std::filesystem::path& path, Ceiling cap)
    : LocalMachine(hap::receipt::read(path), cap) {}

LocalMachine LocalMachine::provision(Ceiling cap) {
    return LocalMachine(hap::receipt::issue(), cap);
}

LocalMachine::LocalMachine(std::vector<uint8_t> issued, Ceiling cap)
    : receipt(std::move(issued)), ceiling(cap) {
    if (!hap::receipt::local(receipt))
        throw std::runtime_error("missing or foreign local receipt, rebuild the compiler here");
    const auto host = hap::host::inspect();
    const auto caches = hap::host::topology(host.mask);
    const auto& f = host.features;
    const bool scalar = cap == Ceiling::scalar;
    const bool sse = cap == Ceiling::sse2;
    const bool wide = cap == Ceiling::native;
    selected = {host.mask,
                f.avx && !sse,
                f.avx2 && !sse,
                scalar,
                f.avx512f && wide,
                f.avx512vl && wide,
                f.fma && !scalar && !sse,
                f.popcnt,
                receipt,
                caches.l2,
                caches.l3,
                caches.l1_data,
                hap::host::feature_mask(f)};
}

Target LocalMachine::target() const {
    return selected;
}

void LocalMachine::check_domain() const {
    if (hap::host::allowed() != selected.affinity
#ifndef _WIN32
        || !hap::receipt::local(receipt)
#endif
    )
        throw std::runtime_error("CPU set changed during compilation, rebuild on this machine");
}

void LocalMachine::describe(std::ostream& out) const {
    out << "Local machine only  logical CPUs=" << hap::host::logical_cpus(selected.affinity)
        << "  cache KiB L1d/L2/L3=" << selected.l1_data_bytes / 1024 << '/' << selected.l2_bytes / 1024 << '/'
        << selected.l3_bytes / 1024 << "  instruction ceiling=";
    switch (ceiling) {
    case Ceiling::native:
        out << "host";
        break;
    case Ceiling::avx2:
        out << "256 bits";
        break;
    case Ceiling::sse2:
        out << "SSE2";
        break;
    case Ceiling::scalar:
        out << "scalar";
        break;
    }
    out << '\n';
}
} // namespace hap::machine
