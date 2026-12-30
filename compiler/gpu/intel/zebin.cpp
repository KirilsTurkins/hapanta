#include "gpu/intel/target.hpp"
#include "gpu/elf.hpp"

#include <array>

namespace hap::gpu::intel {
namespace {
using namespace obj;
enum Sections : uint16_t { none, text, info, compat, names, count };

Bytes environment(uint32_t arity) {
    // All memory arguments use stateful surface addressing. The queue
    // provides the local ID payload. Only the X coordinate is consumed.
    std::string yaml = R"(---
version: '1.58'
kernels:
  - name: hap_map
    execution_env:
      grf_count: 128
      has_no_stateless_write: true
      required_work_group_size: [ 8, 1, 1 ]
      simd_size: 8
    payload_arguments:
      - arg_type: local_size
        offset: 0
        size: 12
)";
    std::string bindings;
    for (uint32_t i = 0; i <= arity; ++i) {
        auto slot = std::to_string(i);
        yaml += "      - arg_type: arg_bypointer\n"
                "        offset: 0\n"
                "        size: 0\n"
                "        arg_index: " +
                slot +
                "\n"
                "        addrmode: stateful\n"
                "        addrspace: global\n"
                "        access_type: readwrite\n"
                "      - arg_type: buffer_address\n"
                "        offset: " +
                std::to_string(16 + 8 * i) +
                "\n"
                "        size: 8\n"
                "        arg_index: " +
                slot + "\n";
        bindings += "      - bti_value: " + slot + "\n        arg_index: " + slot + "\n";
    }
    yaml += "    per_thread_payload_arguments:\n"
            "      - arg_type: local_id\n"
            "        offset: 0\n"
            "        size: 96\n"
            "    binding_table_indices:\n" +
            bindings + "...\n";
    return {yaml.begin(), yaml.end()};
}

Bytes target_notes() {
    Bytes out;
    auto note = [&](uint32_t tag, uint32_t value) {
        put32(out, 8);
        put32(out, 4);
        put32(out, tag);
        elf::append(out, "IntelGT");
        put32(out, value);
    };
    note(1, 33); // Tiger Lake
    note(2, 18); // Gen12LP
    note(3, 0x100);
    note(6, 0x03000000);
    return out;
}
} // namespace

// Native-only Intel GPU ELF. There is deliberately no .spv or build
// options section that could trigger driver compilation of the program.
obj::Bytes zebin(const obj::Bytes& code, uint32_t arity) {
    static_assert(device::intel_width == 8);
    if (!arity || arity > device::max_inputs || code.empty() || code.size() % 64)
        throw std::logic_error("invalid Xe-LP entry");
    std::array<elf::Part, count> parts{};
    auto& strings = parts[names].data;
    strings.push_back(0);
    auto section = [&](Sections i, std::string_view name, uint32_t type, uint32_t flags = 0) {
        parts[i].name = elf::append(strings, name);
        parts[i].type = type;
        parts[i].flags = flags;
        parts[i].align = 8;
    };
    section(text, ".text.hap_map", 1, 6);
    section(info, ".ze_info", 0xff000011);
    section(compat, ".note.intelgt.compat", 7);
    section(names, ".shstrtab", 3);
    parts[text].data = code;
    parts[info].data = environment(arity);
    parts[compat].data = target_notes();
    obj::Bytes image(64);
    const auto shoff = elf::layout(image, parts);
    elf::header(image, {0x7f, 'E', 'L', 'F', 2, 1, 1, 0, 1}, 1, 205, 1, 0, shoff, count, names);
    return image;
}
} // namespace hap::gpu::intel
