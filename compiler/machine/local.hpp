#pragma once

#include "machine/generate.hpp"

#include <filesystem>
#include <iosfwd>

namespace hap::machine {
// Every object originates from an inspected execution domain. A diagnostic
// ceiling can only remove features from the current host's feature set.
enum class Ceiling { native, avx2, sse2, scalar };

class LocalMachine final {
    std::vector<uint8_t> receipt;
    Target selected{};
    Ceiling ceiling;
    LocalMachine(std::vector<uint8_t> issued, Ceiling cap);

  public:
    LocalMachine(const std::filesystem::path&, Ceiling);
    // Offline finalization creates a new local receipt in memory.
    static LocalMachine provision(Ceiling ceiling = Ceiling::native);
    LocalMachine(const LocalMachine&) = delete;
    LocalMachine& operator=(const LocalMachine&) = delete;
    Target target() const;
    void describe(std::ostream&) const;
    void check_domain() const;
};
} // namespace hap::machine
