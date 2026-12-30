#include "x64/value_access.hpp"
#include "x64/value_report.hpp"

namespace hap::x64::value_code {
using namespace ir;
using K = Arg::Kind;
namespace {

// A single primitive can share its caller's return address. Only guards
// need working registers. Their scratch pointer can use a Win64 home
// slot or one word in the System V red zone until the tail transfer.
constexpr unsigned working[]{1, 2, 8, 9};
constexpr uint8_t scratch = host_call::sysv ? 0xf8 : 32;
bool operand(const Arg& arg) {
    return arg.kind != K::value || arg.id() == 2 || arg.id() == 3;
}
bool terminal(const Step& step) {
    if (step.mode != Step::Mode::invoke || step.entry != Step::Entry::dispatch || !step.call.leaf ||
        step.in_wrapper || step.test_only || step.continuation || step.payload ||
        step.pattern != CallPattern::other)
        return false;
    // The third argument may need to be rematerialized after a failed
    // guard. A fifth or sixth would need an outgoing stack area.
    return operand(step.args[0]) && operand(step.args[1]) && step.args[2].kind != K::value &&
           step.args[4].kind == K::null && step.args[5].kind == K::null;
}

class Leaf : public Access {
    void read(unsigned dest, const Arg& arg, const unsigned* regs) {
        if (arg.kind != K::value)
            return static_operand(dest, arg);
        const auto from = regs[arg.id() - 1];
        if (from != dest) {
            byte(from == 8 ? 0x49 : 0x48);
            emit({0x8b, static_cast<uint8_t>(0xc0 | (dest << 3) | (from & 7))});
        }
    }

  public:
    Leaf(obj::Image& image, bool scalar) : Access(image, scalar) {}
    void literal(const std::string& symbol, const Arg& arg) {
        start(symbol);
        read(0, arg, host_call::registers);
        byte(0xc3);
        finish();
    }
    void primitive(const std::string& symbol, const Step& step, const ValueReport& details) {
        start(symbol);
        const auto inputs = step.call.inputs;
        const bool guarded = step.guarded.kind != Guarded::none;
        const auto* regs = guarded ? working : host_call::registers;
        if (guarded)
            receive_inputs();
        // Consume the original left operand before overwriting its slot.
        if (inputs & CallInfo::first)
            read(regs[0], step.args[0], regs);
        if ((inputs & CallInfo::second) && !step.guarded.deferred_second())
            read(regs[1], step.args[1], regs);
        if (guarded) {
            if (inputs & CallInfo::space)
                emit({0x4c, 0x89, 0x4c, 0x24, scratch}); // home R9
            guard(step);
            byte(0xc3);
            finish_digits();
            if (!failures.empty()) {
                for (auto site : failures)
                    here(site);
                emit({0x31, 0xc0, 0xc3}); // decline through the original caller
            }
            if (slow.empty() && (step.guarded.known_view() ||
                                 (step.guarded.kind == Guarded::interval && step.guarded.operand))) {
                finish();
                return;
            }
            if (slow.size() != 1 || slow.front().recovery != Recovery::primitive)
                throw std::logic_error("unexpected value leaf recovery");
            for (auto site : slow.front().branches)
                here(site);
            if (inputs & CallInfo::space)
                emit({0x4c, 0x8b, 0x4c, 0x24, scratch});
        }
        if (step.guarded.deferred_second())
            static_operand(regs[1], step.args[1]);
        if (inputs & CallInfo::third)
            static_operand(regs[2], step.args[2]);
        // A zero return from the helper already means decline. No
        // wrapper check, nested return address or unwind frame is needed.
        if (guarded)
            send_inputs();
        byte(0xe9);
        transfer(step.helper);
        finish();
        details.note("guarded long field reads", extended_reads);
        details.note("SSE2 field reads", vector_reads);
        details.note("primitive tail transfers", 1);
    }
};
} // namespace

bool emit_leaf(obj::Image& image, const std::string& symbol, const ir::Function& fn, const Steps& steps,
               bool scalar, const ValueReport& details, ir::Arg& literal) {
    literal = {};
    const Step* op = nullptr;
    const Arg* result = nullptr;
    Id id = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
        const auto& step = steps[i];
        if (step.mode == Step::Mode::skip)
            continue;
        if (result)
            return false;
        const auto& code = fn.code[i];
        if (code.action == Action::finish && code.target.empty())
            result = &step.args[0];
        else if (!op && code.action == Action::call && code.result && terminal(step)) {
            op = &step;
            id = code.result;
        } else
            return false;
    }
    if (!result)
        return false;
    if (!op && operand(*result)) {
        // Only a complete, instruction-free result may bypass the
        // method after selection. Never cache an argument or a capture.
        using namespace rt::transient;
        if ((result->kind == K::immediate && result->bits) ||
            (result->kind == K::address && result->bits <= UINT32_MAX && (result->bits & mask) == object_tag))
            literal = *result;
        Leaf(image, scalar).literal(symbol, *result);
        details.note(result->kind == K::value ? "direct argument returns" : "direct literal returns", 1);
        return true;
    }
    if (!op || result->kind != K::value || result->id() != id)
        return false;
    Leaf(image, scalar).primitive(symbol, *op, details);
    return true;
}
} // namespace hap::x64::value_code
