#pragma once

#include "driver/link.hpp"
#include "pipeline/compile.hpp"
#include "machine/local.hpp"

#include <optional>

namespace hap::driver {
enum class Action { check, explain, emit };
struct BuildCommand {
    Action action = Action::emit;
    pipeline::Input input;
    pipeline::Options options;
    machine::Ceiling ceiling = machine::Ceiling::native;
    Products products;
    bool verbose = false, before = false, dump = false, allow_unsigned = false;
};

std::optional<BuildCommand> parse_build(int argc, wchar_t** argv);
int build(BuildCommand command, std::ostream& out);
} // namespace hap::driver
