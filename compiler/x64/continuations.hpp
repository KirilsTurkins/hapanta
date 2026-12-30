#pragma once
#include "ir/program.hpp"
#include "common/request_checkpoint.hpp"

#include <optional>
#include <span>

namespace hap::obj {
class Image;
}

namespace hap::x64 {
// A resume point names an instruction in the original equation. Only
// the slot indices are rewritten by register allocation. The destination
// ids address the ordinary body, which retains its own frame layout.
struct Continuation {
    std::string symbol;
    std::string inputs;
    std::vector<ir::Id> destinations;
    size_t start;
    ir::Id alias = 0;

    uint8_t reply() const {
        return static_cast<uint8_t>(inputs.at(CheckpointMask::entry));
    }
    std::span<char> slots() {
        return std::span(inputs).subspan(CheckpointMask::header,
                                         static_cast<uint8_t>(inputs.at(CheckpointMask::count)));
    }
};
using Resumptions = std::span<const Continuation* const>;
std::optional<Continuation> after_request(const ir::Function&, size_t position);
void emit_recovery(obj::Image&, const ir::Function&, Resumptions);
} // namespace hap::x64
