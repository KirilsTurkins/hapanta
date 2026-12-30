#pragma once

#include "common/host_calls.hpp"
#include "ir/program.hpp"

namespace hap::machine {
inline auto imports(const ir::Program& program) {
    // Collect after pruning so pure programs have no OS relocations.
    std::array<bool, host::imports.size()> used{};
    for (auto& body : program.functions)
        for (auto& op : body.code)
            if (op.target == "hp_system" || op.target == "hp_system_now" || op.target == "hp_system_widen" ||
                op.target == "hp_system_project")
                used.at(static_cast<size_t>(op.args[4].bits)) = true;
    return used;
}

#ifndef _WIN32
// These ABI thunks never transfer ownership. The same signed import
// has one destination regardless of the native instruction set.
inline const char* provider(const host::Import& api) {
    switch (api.abi) {
    case host::Abi::store_u64:
        return "hp_posix_wall";
    case host::Abi::query_i64:
        return api.access == host::Access::counter ? "hp_posix_counter" : "hp_posix_frequency";
    case host::Abi::read_buffer:
        return "hp_posix_read";
    case host::Abi::write_buffer:
        return "hp_posix_write";
    case host::Abi::flush_handle:
        return "hp_posix_flush";
    case host::Abi::close_handle:
        return "hp_posix_close";
    }
    throw std::logic_error("unknown system ABI");
}
#endif
} // namespace hap::machine
