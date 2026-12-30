#include "arm64/generate.hpp"
#include "arm64/encoder.hpp"
#include "gpu/emit.hpp"
#include "machine/imports.hpp"

#include <algorithm>

namespace hap::arm64 {
namespace {
class Entries final : public Encoder {
  public:
    explicit Entries(obj::Image& image) : Encoder(image) {}
    void thunk(const host::Import& api) {
        start(std::string(api.symbol));
        transfer(machine::provider(api), false);
    }
    void profile() {
        start("hapanta_requirements", true);
        address(0, "hapanta_local_profile");
        ret();
    }
};
} // namespace

bool supports(const ir::Program& program) {
    return program.byte_maps.empty() && program.recurrences.empty() && program.specializations.empty() &&
           std::ranges::all_of(program.kernels, supports_kernel);
}
void generate(obj::Image& image, const ir::Program& program, Target target, Report& report,
              device::Mode mode) {
    if (!supports(program))
        throw std::invalid_argument("the requested kernel does not have an ARM64 export");
    for (const auto& kernel : program.kernels)
        emit_kernel(image, kernel, target, report);
    report.gpu_targets = gpu::emit(image, program.devices, mode, target.scalar ? 1 : 16, report.details,
                                   [](const std::string&, const gpu::Map&) { return 0u; });
    const auto used = machine::imports(program);
    Entries entries(image);
    for (size_t i = 0; i != used.size(); ++i)
        if (used[i])
            entries.thunk(host::imports[i]);
    for (const auto& fn : program.functions)
        emit_function(image, fn);
}
void requirements(obj::Image& image) {
    Entries(image).profile();
}
} // namespace hap::arm64
