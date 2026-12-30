#pragma once

#include <hapanta/native.hpp>

#include <array>
#include <cstring>

namespace unwind_test {
// The panel is a separate, statically linked routine. The test driver
// gets its distance from the matrix entry from the COFF symbol table.
// Ask Windows to restore a synthetic caller at each instruction boundary
// in the prologue. Only saves that have already run may be read.
inline void panel(DWORD64 pc) {
    DWORD64 base = 0;
    auto* entry = RtlLookupFunctionEntry(pc, &base, nullptr);
    if (!entry || base + entry->BeginAddress != pc)
        throw std::runtime_error("missing panel unwind record");
    constexpr unsigned frame = 184;
    const auto* code = reinterpret_cast<const uint8_t*>(pc);
    const bool vex = code[7] == 0xc5;
    unsigned offset = 0;
    for (unsigned phase = 0; phase <= 9; ++phase) {
        alignas(16) std::array<uint8_t, frame + 72> stack{};
        // Simulate the incoming return address and live vector registers.
        const DWORD64 caller = pc + entry->EndAddress - entry->BeginAddress;
        std::memcpy(stack.data() + frame, &caller, sizeof(caller));
        CONTEXT state{};
        state.ContextFlags = CONTEXT_FULL;
        state.Rip = pc + offset;
        const auto address = reinterpret_cast<DWORD64>(stack.data());
        state.Rsp = address + (phase ? 0u : frame);
        std::array<M128A, 10> expected{};
        for (unsigned i = 0; i < expected.size(); ++i) {
            expected[i].Low = 17 + i;
            expected[i].High = -39 - static_cast<int>(i);
            if (i + 1 < phase)
                std::memcpy(stack.data() + 48 + 16 * i, &expected[i], 16);
            else
                state.FltSave.XmmRegisters[6 + i] = expected[i];
        }
        void* handler = nullptr;
        DWORD64 establisher = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, state.Rip, entry, &state, &handler, &establisher, nullptr);
        if (state.Rsp != address + frame + 8 || state.Rip != caller ||
            std::memcmp(&state.FltSave.XmmRegisters[6], expected.data(), sizeof(expected)))
            throw std::runtime_error("bad panel unwind at prologue offset " + std::to_string(offset));
        // SUB rsp,imm32 is seven bytes. MOVAPS saves have a two-byte
        // opcode, ModRM, SIB, disp8/disp32 and an optional REX prefix.
        // VMOVAPS has a two-byte VEX prefix instead of 0F or REX.0F.
        if (!phase)
            offset = 7;
        else
            offset += (vex || phase > 2 ? 6u : 5u) + (phase > 5 ? 3u : 0u);
    }
}
} // namespace unwind_test
