#include "arm64/encoder.hpp"
#include "arm64/generate.hpp"
#include "machine/frame.hpp"

namespace hap::arm64 {
namespace {
// x0...x5 hold ordinary arguments and x6 is an optional result pointer.
// x9...x11 are scratch. Leave the platform register x18 untouched.
// Live values across calls occupy the shared SSA frame's reusable slots.
class Application final : public Encoder {
    const machine::Frame frame;

    void prologue() {
        insn(0xa9bf7bfd); // stp fp, lr, [sp, #-16]!
        insn(0x910003fd); // mov fp, sp
        if (frame.size & 15)
            throw std::logic_error("misaligned ARM64 frame");
        if (frame.size >= 4096) {
            // Touch every 4 KiB, including on hosts with larger pages.
            literal(10, frame.size >> 12);
            const auto body = insn(0xd14007ff); // sub sp, sp, #1, lsl #12
            insn(0xf90003ff);                   // str xzr, [sp]
            insn(0xf100054a);                   // subs x10, x10, #1
            patch(insn(0x54000001), body);      // b.ne
        }
        if (auto tail = frame.size & 4095)
            insn(0xd10003ff | (tail << 10));
    }
    void stack(unsigned reg, ir::Id id, bool load) {
        const auto offset = frame.slots.at(id);
        if (!offset) {
            if (load)
                throw std::logic_error("missing ARM64 value slot");
            return;
        }
        if (offset / 8 < 4096)
            insn((load ? 0xf94003e0 : 0xf90003e0) | ((offset / 8) << 10) | reg);
        else {
            literal(11, offset);
            insn((load ? 0xf86b6be0 : 0xf82b6be0) | reg); // [sp, x11]
        }
    }
    void argument(unsigned reg, const ir::Arg& a) {
        using K = ir::Arg::Kind;
        switch (a.kind) {
        case K::value:
            if (!a.id())
                copy(reg, 31);
            else if (frame.forwarded.at(a.id()))
                copy(reg, 0);
            else
                stack(reg, a.id(), true);
            break;
        case K::immediate:
            literal(reg, a.bits);
            break;
        case K::address:
            address(reg, a.text);
            break;
        case K::string:
            address(reg, image.string(a.text));
            break;
        case K::null:
            copy(reg, 31); // xzr
            break;
        }
    }

    void call(const ir::Instruction& op, std::vector<size_t>& exits) {
        if (op.target == "hp_capture" && op.args[1].kind == ir::Arg::Kind::immediate) {
            // Verified dense closure environments use one-based ordinals.
            argument(0, op.args[0]);
            const auto offset = machine::capture_offset(op.args[1].bits);
            if (offset && offset < 4096)
                insn(0x91000000 | static_cast<uint32_t>(offset << 10));
            else if (offset) {
                literal(9, offset);
                insn(0x8b090000); // add x0, x0, x9
            }
        } else {
            // A forwarded result can occupy several argument positions.
            // Set x0 last so that all copies read the original result.
            for (size_t r = op.args.size(); r-- > 0;)
                argument(static_cast<unsigned>(r), op.args[r]);
            const bool project = op.target == "hp_system_project";
            if (project)
                insn(0x910003e6); // mov x6, sp
            transfer(op.target, true);
            if (project) {
                const auto matched = insn(0xb5000000); // cbnz x0
                insn(0xf94003e0);                      // ldr x0, [sp]
                exits.push_back(insn(0x14000000));
                here(matched);
            }
        }
        if (op.result)
            stack(0, op.result, false);
    }

  public:
    Application(obj::Image& image, const ir::Function& fn) : Encoder(image), frame(machine::layout(fn)) {}
    void generate(const ir::Function& fn) {
        using A = ir::Action;
        const auto begin = start(fn.symbol, fn.visible);
        prologue();
        for (unsigned i = 0; i < 3; ++i)
            stack(i, i + 1, false);
        std::map<std::string, std::vector<size_t>> pending;
        std::vector<size_t> exits;
        for (const auto& op : fn.code) {
            switch (op.action) {
            case A::call:
                call(op, exits);
                break;
            case A::finish:
                argument(0, op.args[0]);
                if (&op != &fn.code.back())
                    exits.push_back(insn(0x14000000));
                break;
            case A::jump_if:
            case A::jump_unless:
                argument(0, op.args[0]);
                // Skip one B on the opposite condition, preserving the
                // full 26-bit branch range for large generated functions.
                insn(op.action == A::jump_if ? 0xb4000040 : 0xb5000040);
                pending[op.target].push_back(insn(0x14000000));
                break;
            case A::exit_if:
            case A::exit_unless: {
                argument(0, op.args[0]);
                const auto skip = insn(op.action == A::exit_if ? 0xb4000000 : 0xb5000000);
                argument(0, op.args[1]);
                exits.push_back(insn(0x14000000));
                here(skip);
                break;
            }
            case A::label:
                for (auto use : pending[op.target])
                    here(use);
                pending.erase(op.target);
                break;
            }
        }
        if (!pending.empty() || fn.code.empty() || fn.code.back().action != A::finish)
            throw std::logic_error("missing ARM64 result or label in " + fn.title);
        for (auto use : exits)
            here(use);
        insn(0x910003bf); // mov sp, fp
        insn(0xa8c17bfd); // ldp fp, lr, [sp], #16
        ret();
        unwind(fn.symbol, begin);
    }
};
} // namespace

void emit_function(obj::Image& image, const ir::Function& fn) {
    Application(image, fn).generate(fn);
}
} // namespace hap::arm64
