#include "machine/generate.hpp"
#include "machine/local.hpp"
#ifdef __aarch64__
#include "arm64/generate.hpp"
#else
#include "x64/generate.hpp"
#endif

namespace hap::machine {
#ifdef __aarch64__
namespace backend = hap::arm64;
#else
namespace backend = hap::x64;
#endif

obj::Image emit(const ir::Program& program, const LocalMachine& machine, Report& report, bool managed,
                device::Mode mode) {
    const auto target = machine.target();
    obj::Image image;
    backend::generate(image, program, target, report, mode);
    const uint8_t flags =
        static_cast<uint8_t>((report.avx2 ? 1 : 0) | (report.avx512f ? 2 : 0) | (report.avx512vl ? 4 : 0) |
                             (report.fma ? 8 : 0) | (report.popcnt ? 16 : 0));
    const auto lanes = static_cast<uint8_t>(report.avx512f ? 16 : report.avx ? 8 : 4);
    image.define("hapanta_local_profile", obj::Area::data);
    auto& data = image[obj::Area::data].bytes;
    data.insert(data.end(), {'H', 'A', 'P', '7', static_cast<uint8_t>(managed ? 2 : 1), lanes,
                             static_cast<uint8_t>(report.avx), flags});
    obj::put64(data, target.affinity);
    obj::put32(data, obj::checked(target.receipt.size()));
    obj::put32(data, target.host_features);
    obj::put32(data, target.l1_data_bytes);
    obj::put32(data, target.l2_bytes);
    obj::put32(data, target.l3_bytes);
    obj::put32(data, static_cast<uint32_t>(report.gpu_targets.standard));
    obj::put32(data, static_cast<uint32_t>(report.gpu_targets.extended));
    data.insert(data.end(), target.receipt.begin(), target.receipt.end());
    backend::requirements(image);
    report.code_bytes = image[obj::Area::text].bytes.size();
    machine.check_domain();
    return image;
}
} // namespace hap::machine
