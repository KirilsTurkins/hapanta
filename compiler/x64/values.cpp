#include "x64/values.hpp"
#include "x64/byte_class.hpp"
#include "x64/value_access.hpp"
#include "x64/value_cases.hpp"
#include "x64/value_plan.hpp"
#include "x64/value_literals.hpp"
#include "x64/value_partitions.hpp"
#include "x64/value_report.hpp"
#include "x64/value_requests.hpp"
#include "x64/value_series.hpp"
#include "x64/value_utf8.hpp"
#include "common/form_info.hpp"
#include "common/request_checkpoint.hpp"
#include "common/value_node.hpp"
#include "common/value_restart.hpp"
#include "common/value_space.hpp"

#include <algorithm>
#include <set>

namespace hap::x64 {
namespace {
using namespace ir;
using namespace rt::transient;
using namespace value_code;
using K = Arg::Kind;
using A = Action;

// The fourth register normally carries a thread-owned scratch region.
// Keep the two optional outgoing words separate from all input and
// result slots, even across a nested native call.
class Emitter : public Access {
    std::vector<size_t> exits;
    const Homes& homes;
    Id resident = 0;
    unsigned arguments = 48;
    unsigned tail = 0;
    unsigned selections = 0;
    unsigned selection(const Step& step) const {
        if (!step.selection_slot || step.selection_slot > homes.selections)
            throw std::logic_error("unavailable selector slot");
        return selections + 8 * (step.selection_slot - 1);
    }
    unsigned offset(Id i) const {
        auto slot = homes.slot.at(i);
        if (i && !slot)
            throw std::logic_error("unavailable temporary value");
        return arguments + 8 * slot;
    }
    void local(unsigned opcode, unsigned reg, unsigned displacement) {
        byte(reg >= 8 ? 0x4c : 0x48);
        byte(opcode);
        byte((displacement < 128 ? 0x44 : 0x84) | ((reg & 7) << 3));
        byte(0x24);
        if (displacement < 128)
            byte(displacement);
        else
            word(displacement);
    }
    void copy(unsigned dst, unsigned src) {
        byte(0x48 | (dst >= 8 ? 4 : 0) | (src >= 8 ? 1 : 0));
        emit({0x8b, static_cast<uint8_t>(0xc0 | (dst & 7) << 3 | (src & 7))});
    }
    void incoming(Id id, unsigned from) {
        if (!homes.incoming.at(id))
            return;
        if (auto reg = homes.reg.at(id))
            copy(reg, from);
        else
            local(0x89, from, offset(id));
    }
    void capture(unsigned dest, unsigned displacement) {
        // With only one or two loads, use the eventual destination to
        // hold the environment pointer until the indexed read.
        const auto base = homes.keep_env ? env_reg : dest;
        if (!homes.keep_env)
            local(0x8b, base, offset(1));
        const auto mode = displacement == 0 ? 0u : displacement < 128 ? 1u : 2u;
        byte(0x48 | (dest >= 8 ? 4 : 0) | (base >= 8 ? 1 : 0));
        emit({0x8b, static_cast<uint8_t>((mode << 6) | ((dest & 7) << 3) | (base & 7))});
        if (mode == 1)
            byte(displacement);
        else if (mode == 2)
            word(displacement);
    }
    void load(unsigned reg, const Arg& value) {
        if (value.kind == K::value) {
            if (resident && resident == value.id()) {
                if (reg)
                    emit({static_cast<uint8_t>(reg >= 8 ? 0x49 : 0x48), 0x89,
                          static_cast<uint8_t>(0xc0 | (reg & 7))});
                return;
            }
            if (!reg)
                resident = 0;
            const auto displacement = homes.capture.at(value.id());
            if (displacement >= 0)
                capture(reg, static_cast<unsigned>(displacement));
            else if (value.id() == 1 && homes.keep_env)
                copy(reg, env_reg);
            else if (auto source = homes.reg.at(value.id()))
                copy(reg, source);
            else
                local(0x8b, reg, offset(value.id()));
            return;
        }
        if (!reg)
            resident = 0;
        static_operand(reg, value);
    }
    // The layout pass has proved matching scalar tags. Zero and vector
    // results still take the checked helper at every other site.
    void scalar(const Step& step) {
        const auto& op = step.helper;
        const auto& args = step.args;
        if (op == "hp_local_guard") {
            // Only a proved compact mask can reach this instruction.
            // Descriptors have bit 0 set. Both scalar flags have it clear.
            static_assert((object_tag & 1) && !((yes | no) & 1));
            load(0, args[0]);
            emit({0xa8, 0x01});               // test al,1
            failures.push_back(branch(0x85)); // jnz
            return;
        }
        if (op == "hp_local_not") {
            load(0, args[1]);
            emit({0x83, 0xf0, static_cast<uint8_t>(yes ^ no)}); // xor eax,8
            return;
        }
        // Preserve the second input first if it was resident in RAX.
        load(2, args[1]);
        load(0, args[0]);
        if (step.condition) {
            emit({0x48, 0x39, 0xd0}); // cmp rax,rdx
            if (!step.test_only) {
                emit({0x0f, static_cast<uint8_t>(step.condition + 16), 0xc0}); // setcc al
                emit({0x0f, 0xb6, 0xc0});                                      // movzx eax,al
                emit({0x8d, 0x04, 0xc5});                                      // lea eax,[rax*8+4]
                word(no);
            }
            return;
        }
        if (op == "hp_local_and" || op == "hp_local_or") {
            emit({static_cast<uint8_t>(op == "hp_local_and" ? 0x21 : 0x09), 0xd0});
            return;
        }
        arithmetic(op, static_cast<uint8_t>(step.literal));
    }
    void helper(const Step& step) {
        const auto& args = step.args;
        if (step.call.inputs & CallInfo::third)
            if (step.helper != "hp_local_inline_env")
                load(8, args[2]);
        if (step.call.inputs & CallInfo::space) {
            if (homes.keep_space)
                copy(9, space_reg);
            else
                local(0x8b, 9, offset(0));
        }
        send_inputs();
        if (step.pure_tail()) {
            local(0x8d, host_call::destination(4), tail);
            if constexpr (!host_call::sysv)
                local(0x89, 10, 32);
        }
        for (unsigned i = 4; i < 6; ++i) {
            if (args[i].kind == K::null)
                continue;
            load(host_call::destination(i), args[i]);
            if (host_call::on_stack(i))
                local(0x89, 10, host_call::slot(i));
        }
        if (step.continuation) {
            local(0x8d, 10, offset(0));
            local(0x89, 10, host_call::slot(6));
            load(10, Arg::addr(step.continuation->symbol));
            local(0x89, 10, host_call::slot(7));
            load(10, Arg::str(step.continuation->inputs));
            local(0x89, 10, host_call::slot(8));
        }
        call(step.helper);
    }
    // Only the frame base and the binding are live across an expanded
    // entry check. The expanded body reads its arguments from their
    // original homes. Slots 32 and 40 follow the Win64 home space.
    void check_form(const FormCheck& path) {
        here(path.branch);
        local(0x89, 0, 32);
        local(0x89, 1, 40);
        copy(9, homes.keep_space ? space_reg : 0);
        if (!path.left)
            copy(2, 8);
        emit({0x31, 0xc9, 0x41, 0xb8});
        word(static_cast<uint32_t>(FormPart::form));
        invoke("hp_local_form_part");
        emit({0x48, 0x83, 0xf8, yes});
        failures.push_back(branch(0x85)); // concrete or unknown
        local(0x8b, 1, 40);
        local(0x8b, 0, 32);
        resolve(branch(0), path.resume);
    }

    // RCX and RDX still contain the original operands. The fourth
    // argument points to one word beyond the Win64 home space. Do
    // not read it if a malformed selector declined the entire probe.
    void probe_call(const Step& step) {
        const bool field = step.helper == "hp_local_has";
        if (field)
            load(8, step.args[2]);
        local(0x8d, 9, 32);
        invoke(field ? "hp_local_field_pair" : "hp_local_path_pair");
        emit({0x48, 0x85, 0xc0});
        failures.push_back(branch(0x84));
        local(0x8b, 10, 32);
    }

    // The full primitive has returned a flag. Reuse the same branch
    // as the hot comparison. The encodings are ordered no < yes under
    // both signed and unsigned comparison. Reverse them for < and <=.
    void branch_flags(const Step& step) {
        if (step.mask_test()) {
            emit({0xa8, 1}); // A vector, even of length one, must decline.
            failures.push_back(branch(0x85));
        }
        static_assert(no < yes && yes < 128);
        uint8_t threshold;
        switch (step.condition) {
        case 0x82: // below
        case 0x8c: // less
        case 0x86: // below or equal
        case 0x8e: // less or equal
            emit({0x83, 0xf0, static_cast<uint8_t>(yes ^ no)});
            threshold = step.condition == 0x82 || step.condition == 0x8c ? yes : no;
            break;
        case 0x84: // equal
        case 0x83: // above or equal
        case 0x8d: // greater or equal
            threshold = yes;
            break;
        case 0x85: // unequal
        case 0x87: // above
        case 0x8f: // greater
            threshold = no;
            break;
        default:
            throw std::logic_error("unexpected comparison condition");
        }
        emit({0x83, 0xf8, threshold}); // cmp eax,threshold
    }

    void slow_calls(bool dead) {
        if (slow.empty() && form_checks.empty())
            return;
        std::vector<size_t> declines;
        if (!dead)
            declines.push_back(branch(0));
        finish_digits();
        for (const auto& check : form_checks)
            check_form(check);
        for (auto& path : slow) {
            for (auto jump : path.branches)
                here(jump);
            if (path.recovery == Recovery::paired) {
                probe_call(*path.step);
                resolve(branch(0), path.resume);
                continue;
            }
            if (path.step->entry == Step::Entry::captured) {
                // Both the uncommon binding and a decline after entry
                // have stable operands, even if the body clobbered RAX.
                // A failed binding must never seed a later direct call.
                // A decline *inside* the body already matched its target.
                if (path.step->selection_slot && !path.step->reuse_selection &&
                    path.recovery == Recovery::primitive) {
                    emit({0x45, 0x31, 0xd2}); // xor r10d,r10d
                    local(0x89, 10, selection(*path.step));
                }
                // Only an entered, declined body saved the handle mark.
                // Its ordinary retry needs the original arguments alone.
                if (path.recovery == Recovery::complete) {
                    local(0x8b, host_call::destination(0), 40);
                    call("hp_local_rewind");
                }
                resident = 0;
                load(1, path.step->args[0]);
                load(2, path.step->args[1]);
            }
            // The helper performs the child's own entry checks.
            // Account for its expanded parent on both retry paths.
            if (path.step->in_wrapper)
                change_depth(1);
            const bool complete = path.recovery == Recovery::complete;
            if (complete || guarded_pattern(path.step->pattern)) {
                Step retry;
                retry.helper = complete ? "hp_local_complete" : "hp_local_dynamic";
                retry.args[2] = path.step->args[2];
                retry.args[4] = path.step->args[5];
                helper(retry);
            } else {
                if (path.step->guarded.deferred_second())
                    static_operand(2, path.step->args[1]);
                helper(*path.step);
            }
            if (path.step->in_wrapper)
                change_depth(-1);
            if (path.step->entry == Step::Entry::captured && path.step->output.tag != Tag::unknown) {
                test_result(path.step->output.tag);
                resolve(branch(0x84), path.resume);
                declines.push_back(branch(0));
                continue;
            }
            emit({0x48, 0x85, 0xc0});
            if (path.step->test_only) {
                declines.push_back(branch(0x84));
                branch_flags(*path.step);
                resolve(branch(0), path.resume);
            } else {
                resolve(branch(0x85), path.resume);
                declines.push_back(branch(0));
            }
        }
        for (auto jump : declines)
            here(jump);
    }

    // Store a result without touching the other volatile registers.
    // In particular a paired probe still has its second result in R10.
    void result(Id id) {
        resident = id;
        if (auto reg = homes.reg.at(id))
            copy(reg, 0);
        else if (homes.slot.at(id))
            local(0x89, 0, offset(id));
    }

    void probe(const Step& test, Id exists) {
        load(1, test.args[0]);
        load(2, test.args[1]);
        if (test.guarded.kind == Guarded::field)
            member(test, true);
        else
            probe_call(test);
        // A guard commonly consumes RAX at the very next instruction.
        // Save the payload directly from R10, keeping that flag resident.
        if (auto reg = homes.reg.at(test.payload))
            copy(reg, 10);
        else if (homes.slot.at(test.payload))
            local(0x89, 10, offset(test.payload));
        result(exists);
    }

    void calculate(const Step& step, const Arg* alternative) {
        auto& args = step.args;
        switch (step.mode) {
        case Step::Mode::skip:
            break;
        case Step::Mode::byte_test:
            load(0, args[0]);
            byte_test(step);
            break;
        case Step::Mode::scalar:
            scalar(step);
            break;
        case Step::Mode::vector_literal:
            throw std::logic_error("unpooled vector literal");
        case Step::Mode::decline:
            failures.push_back(branch(0));
            break;
        case Step::Mode::alias:
            load(0, args[0]);
            break;
        case Step::Mode::constant:
            load(0, Arg::imm(step.literal));
            break;
        case Step::Mode::partition:
            // The first result points to an array of descriptors. Each
            // projection is a constant multiple of the aligned node size.
            load(0, args[0]);
            emit({0x48, 0x8d, 0x40, static_cast<uint8_t>(step.literal)});
            break;
        case Step::Mode::offset:
            // Successful search offsets are nonnegative. On a miss,
            // an optional member is unit and a required read must
            // resume at its checked site with the original diagnostic.
            load(0, args[0]);
            emit({0x48, 0x85, 0xc0});
            if (step.literal) {
                byte(0xba);
                word(nothing);
                emit({0x48, 0x0f, 0x48, 0xc2}); // cmovs rax,rdx
            } else
                failures.push_back(branch(0x88)); // js
            break;
        case Step::Mode::guarded_env:
            if (args[0].kind != K::null)
                load(1, args[0]);
            if (!step.proved_form) {
                load(2, args[1]);
                load(8, args[2]);
            }
            if (!homes.keep_space)
                local(0x8b, 0, offset(0));
            inline_entry(step, homes.keep_space ? space_reg : 0);
            break;
        case Step::Mode::budget:
        case Step::Mode::self:
        case Step::Mode::assert_true:
            if (step.mode == Step::Mode::assert_true)
                load(1, args[0]);
            if (!homes.keep_space)
                local(0x8b, 0, offset(0));
            frame_access(step, homes.keep_space ? space_reg : 0);
            break;
        case Step::Mode::capture: {
            load(0, args[0]);
            // The IR verifier checks all capture ordinals. Indexed
            // environments have one layout across both entry paths.
            if (step.literal < 128) {
                emit({0x48, 0x8b, 0x40, static_cast<uint8_t>(step.literal)});
            } else {
                emit({0x48, 0x8b, 0x80});
                word(static_cast<uint32_t>(step.literal));
            }
            break;
        }
        case Step::Mode::record:
            load(1, step.member(0));
            if (step.literal >= 2)
                load(2, step.member(1));
            if (step.literal >= 3)
                load(8, step.member(2));
            if (step.literal == 4)
                load(11, step.member(3));
            if (step.literal <= 2)
                load(8, args[2]);
            if (homes.keep_space)
                copy(9, space_reg);
            else
                local(0x8b, 9, offset(0));
            record(step);
            break;
        case Step::Mode::gather:
        case Step::Mode::invoke:
            if (step.entry != Step::Entry::dispatch) {
                if (step.entry == Step::Entry::captured) {
                    if (step.reuse_selection)
                        local(0x8b, 1, selection(step));
                    else {
                        load(1, args[0]);
                        if (step.selection_slot)
                            local(0x89, 1, selection(step));
                    }
                }
                load(2, args[1]);
                load(8, args[2]);
                direct_call(step);
                break;
            }
            if (step.mode == Step::Mode::gather)
                local(0x8d, 1, offset(0));
            else if (step.call.inputs & CallInfo::first)
                load(1, args[0]);
            if ((step.call.inputs & CallInfo::second) && !step.guarded.deferred_second())
                load(2, args[1]);
            if (step.guarded.kind != Guarded::none) {
                if (step.guarded.kind == Guarded::mapped_stream) {
                    if (!homes.keep_space)
                        local(0x8b, 0, offset(0));
                    predicate(step, homes.keep_space ? space_reg : 0);
                    break;
                }
                if (step.guarded.kind == Guarded::projection) {
                    if (homes.keep_space)
                        copy(9, space_reg);
                    else
                        local(0x8b, 9, offset(0));
                }
                guard(step);
                break;
            }
            helper(step);
            emit({0x48, 0x85, 0xc0}); // test rax,rax
            if (alternative) {
                // A verified read-tag borrows a nonzero payload from a
                // stable source. Zero means the other alternative won.
                // Return that source directly. Declining would replay
                // the producer on every level of a failed recursive bind.
                const auto matched = branch(0x85);
                resident = 0;
                load(0, *alternative);
                exits.push_back(branch(0));
                here(matched);
            } else
                failures.push_back(branch(0x84));
            break;
        case Step::Mode::join:
            // Every incoming exit left its result in RAX.
            break;
        case Step::Mode::branch:
            throw std::logic_error("invalid control transfer in temporary value method");
        }
    }

  public:
    Emitter(obj::Image& out, const Homes& homes_, bool scalar) : Access(out, scalar), homes(homes_) {}
    void method(const std::string& symbol, const Function& fn, const Steps& steps, Word series,
                const ValueReport& details) {
        size_t probes = 0, tag_exits = 0;
        for (const auto& step : steps)
            if (step.continuation && !host_call::sysv)
                arguments = 80;
        auto begin = start(symbol);
        const auto extra = unsigned(homes.keep_env) + unsigned(homes.keep_space) +
                           static_cast<unsigned>(homes.preserved.size());
        selections = arguments + 8 * (homes.count + extra);
        auto used = selections + 8 * homes.selections;
        if (std::ranges::any_of(steps, [](auto& step) { return step.pure_tail(); })) {
            tail = used;
            used += sizeof(TailState);
        }
        const auto frame = (used & ~15u) + 8;
        adjust(frame, true);
        const auto prolog = static_cast<uint8_t>(bytes.size() - begin);
        std::vector<obj::RegisterSave> saves;
        auto save = [&](unsigned reg) {
            auto slot = arguments + 8 * (homes.count + static_cast<unsigned>(saves.size()));
            local(0x89, reg, slot);
            saves.push_back({reg, unsigned(bytes.size() - begin), slot, true});
        };
        if (homes.keep_env)
            save(env_reg);
        if (homes.keep_space)
            save(space_reg);
        for (auto reg : homes.preserved)
            save(reg);
        receive_inputs();
        if (homes.keep_env)
            copy(env_reg, 1);
        if (homes.keep_space)
            copy(space_reg, 9);
        incoming(0, 9);
        incoming(1, 1);
        incoming(2, 2);
        incoming(3, 8);
        if (tail) {
            // Save once, outside the back edge. R9 is the incoming Space*.
            emit({0x49, 0x8b, 0x41, offsetof(SpaceState, cursor)});
            local(0x89, 0, tail + offsetof(TailState, mark));
            emit({0x31, 0xc0});
            local(0x89, 0, tail + offsetof(TailState, self));
        }
        if (series) {
            // The original arguments and Space* are still in RDX/R8/R9.
            // Their nonvolatile homes also serve the full fallback.
            load(1, Arg::imm(series));
            invoke("hp_local_series");
            emit({0x48, 0x85, 0xc0});
            exits.push_back(branch(0x85));
        }
        auto first = bytes.size();
        std::map<std::string, std::vector<size_t>> pending;
        std::vector<bool> matched(fn.values + 1);
        auto spellings = spelling_cases(fn, steps);
        std::span<SpellingCase> cases(spellings);
        size_t shared = 0;
        bool dead = false;
        for (size_t i = 0; i < fn.code.size(); ++i) {
            const auto& op = fn.code[i];
            const auto& args = steps[i].args;
            if (dead && (op.action != A::label || !pending.contains(op.target)))
                continue;
            if (steps[i].mode == Step::Mode::skip)
                continue;
            while (!cases.empty() && cases.front().decision < i)
                cases = cases.subspan(1);
            auto* choice = cases.empty() ? nullptr : &cases.front();
            if (op.action == A::call) {
                // An earlier arm may have been unreachable. A later
                // entry can only share a test if its code was emitted.
                if (choice && choice->test == i && (choice->count || choice->hit)) {
                    // A representation miss executes the original helpers
                    // in order. Other entries still reach their own test.
                    load(1, args[0]);
                    if (choice->count) {
                        dispatch_spellings(steps, cases.first(choice->count));
                        shared += choice->count;
                    }
                    load(2, args[1]);
                    helper(steps[i]);
                    emit({0x48, 0x85, 0xc0});
                    failures.push_back(branch(0x84));
                    branch_flags(steps[i]);
                    resident = 0;
                    continue;
                }
                if (steps[i].payload) {
                    probe(steps[i], op.result);
                    ++probes;
                    continue;
                }
                // hp_expect_tag uses the same helper and must still decline
                // on a mismatch. Only hp_read_tag carries a forwarding exit.
                const Arg* alternative = nullptr;
                if (op.target == "hp_read_tag" && steps[i].helper == "hp_local_read_tag" &&
                    i + 1 < steps.size() && fn.code[i + 1].action == A::exit_unless) {
                    alternative = &steps[i + 1].args[1];
                    ++tag_exits;
                }
                calculate(steps[i], alternative);
                resident = 0;
                if (steps[i].mode == Step::Mode::decline) {
                    dead = true;
                    continue;
                }
                if (!i && steps[i].helper == "hp_local_countdown") {
                    // This guard is paid once, before the first iteration.
                    first = bytes.size();
                    continue;
                }
                if (op.target == "hp_recur" && steps[i].mode == Step::Mode::invoke) {
                    // The single untyped equation has accepted the next
                    // arguments. Read both before overwriting either slot.
                    load(2, args[1]);
                    load(8, args[2]);
                    if (steps[i].moves_arguments()) {
                        // A moved pair replaces both words, including any
                        // aliases, before either can be observed again.
                        emit({0x48, 0x83, 0xf8, yes});
                        auto reuse = branch(0x84);
                        emit({0x48, 0x8b, 0x10, 0x4c, 0x8b, 0x40, offsetof(TailArguments, right)});
                        here(reuse);
                    }
                    incoming(2, 2);
                    incoming(3, 8);
                    resolve(branch(0), first);
                    dead = true;
                    continue;
                }
                if (op.result) {
                    // A read-tag miss has already exited. A successful
                    // payload is present even when it encodes false.
                    matched[op.result] = op.target == "hp_read_tag";
                    result(op.result);
                }
            } else if (op.action == A::label) {
                resident = 0;
                dead = false;
                for (auto use : pending[op.target])
                    here(use);
                pending.erase(op.target);
            } else if (op.action == A::finish) {
                load(0, args[0]);
                if (!op.target.empty()) {
                    // A private return inside an expanded equation.
                    if (i + 1 < fn.code.size() && fn.code[i + 1].action == A::label &&
                        fn.code[i + 1].target == op.target)
                        continue;
                    pending[op.target].push_back(branch(0));
                } else
                    exits.push_back(branch(0));
                dead = true;
            } else {
                const bool present = matched.at(op.args[0].id());
                const bool positive = op.action == A::jump_if || op.action == A::exit_if;
                if (present && !positive)
                    continue;
                auto take = steps[i].condition ? steps[i].condition : uint8_t{0x85};
                if (!positive)
                    take ^= 1;
                if (!present && !steps[i].condition) {
                    load(0, args[0]);
                    emit({0x48, 0x83, 0xf8, static_cast<uint8_t>(no)});
                }
                const auto* arm = choice && choice->decision == i && choice->hit ? choice : nullptr;
                if (op.action == A::jump_if || op.action == A::jump_unless) {
                    auto& target = pending[op.target];
                    target.push_back(branch(present ? 0 : take));
                    if (arm) {
                        here(*arm->hit);
                        if (arm->miss)
                            target.push_back(*arm->miss);
                    }
                    dead = present;
                } else {
                    size_t skip{};
                    if (!present)
                        skip = branch(take ^ 1);
                    if (arm)
                        here(*arm->hit);
                    load(0, args[1]);
                    exits.push_back(branch(0));
                    if (!present)
                        here(skip);
                    if (arm && arm->miss)
                        here(*arm->miss);
                    dead = present;
                }
                resident = 0;
            }
        }
        if (!pending.empty())
            throw std::logic_error("missing label in temporary value method");
        slow_calls(dead);
        for (auto failed : failures)
            here(failed);
        emit({0x31, 0xc0});
        for (auto exit : exits)
            here(exit);
        for (auto& saved : saves)
            local(0x8b, saved.reg, saved.offset);
        adjust(frame, false);
        byte(0xc3);
        finish();
        image.frame(symbol, bytes.size() - begin, prolog, frame, saves);
        details.note("shared spelling tests", shared);
        details.note("paired record lookups", probes);
        details.note("direct tag exits", tag_exits);
        details.note("guarded long field reads", extended_reads);
        details.note("SSE2 field reads", vector_reads);
    }
};
bool accepts_method(const Instruction& op) {
    return op.action == A::call && op.args[0].kind == K::address &&
           (op.target == "hp_rule_p" || op.target == "hp_rule_c" || op.target == "hp_rule_pp" ||
            op.target == "hp_rule_pc" || op.target == "hp_rule_cp" || op.target == "hp_rule_cc" ||
            op.target == "hp_function" || op.target == "hp_rule_literal");
}
} // namespace
ValueMethods::ValueMethods(obj::Image& image, const ir::Program& program, Target target, Report& report) {
    if (!program.optimized)
        return;
    // End a tail batch at a fraction of this host's L1 data
    // cache. The unused region is available to nested equations.
    const auto batch = std::clamp(target.l1_data_bytes / 4, minimum_batch, maximum_batch);
    bool utf8 = false;
    Known known;
    Leaves leaves;
    LiteralPool literals;
    ByteClasses classes(program);
    Partitions partitions(target);
    std::set<std::string> candidates;
    for (const auto& fn : program.functions)
        for (const auto& op : fn.code)
            if (accepts_method(op))
                candidates.insert(op.args[0].text);
    for (const auto& fn : program.functions) {
        if (!candidates.contains(fn.symbol))
            continue;
        auto steps = plan(fn, entries, known, batch);
        if (steps.empty())
            continue;
        // A private rule may disappear completely when its only call
        // is expanded. Check reachability on the resulting graph.
        const auto request = request_entry(fn, steps);
        Function expanded;
        const auto combined = leaves.expand(fn, steps, expanded);
        const auto& body = combined ? expanded : fn;
        if (!prune(body, steps))
            continue;
        auto symbol = fn.symbol + "$values";
        std::vector<const Continuation*> resumptions;
        size_t reloaded = 0;
        for (const auto& step : steps) {
            if (!step.continuation)
                continue;
            const auto& point = *step.continuation;
            resumptions.push_back(&point);
            reloaded +=
                CheckpointMask::captures(static_cast<uint8_t>(point.inputs.at(CheckpointMask::flags)));
        }
        if (!resumptions.empty())
            emit_recovery(image, fn, resumptions);
        ValueReport details{fn.title, report};
        if (request != RequestEntry::general) {
            auto descriptor = request_plan(fn, request);
            details.note("unchanged request arguments", descriptor[RequestPlan::arity] != 0);
            requests.emplace(fn.symbol, std::move(descriptor));
            details.note(
                request == RequestEntry::transfer ? "terminal request transfers" : "request calculations", 1);
        }
        details.note("request continuations", resumptions.size());
        if (resumptions.size() > 1)
            details.note("shared recovery entries", resumptions.size());
        details.note("deferred capture restores", reloaded);
        remember(known, fn);
        if (!combined)
            leaves.remember(fn, steps, known);
        details.note("fused byte classes", group_values(body, steps, classes));
        details.note("shared byte searches", partitions.group(body, steps));
        details.grouped(steps);
        const auto projections = project_records(body, steps);
        details.expanded(steps, combined);
        details.note("proved form arguments", projections.arguments);
        details.note("folded form inspections", projections.inspections);
        details.note("static record projections", projections.fields);
        details.note("direct record comparisons", projections.matches);
        details.note("projected branch results", projections.branches);
        details.note("unboxed searches", projections.searches);
        const auto pooled = literals.collect(image, body, steps);
        details.note("pooled vector forms", pooled.dimensions);
        details.note("pooled vector literals", pooled.vectors);
        details.note("pooled record literals", pooled.records);
        details.note("folded vector observations", pooled.folded);
        details.note("direct byte slice comparisons", match_byte_slices(body, steps));
        const auto spans = classes.bind_spans(steps, target);
        details.note("whole-span byte reductions", spans.reductions);
        details.note("whole-span byte positions", spans.positions);
        details.note("fused radix checks", check_digits(body, steps));
        const auto checks = bind_utf8(steps, target);
        details.note("AVX2 UTF-8 prefixes", checks);
        utf8 |= checks != 0;
        const auto series = closed_series(body, steps);
        details.note("closed tail series", series != 0);
        auto homes = assign(body, steps);
        details.note("guarded field offsets", std::ranges::count_if(steps, [](const Step& step) {
                         return step.guarded.kind == Guarded::field && step.field_slot;
                     }));
        if (std::ranges::any_of(steps, &Step::moves_arguments))
            details.note("tail scratch bytes", batch);
        if (auto method = known.find(fn.symbol); method != known.end())
            method->second.output = homes.output;
        ir::Arg literal;
        if (!series && emit_leaf(image, symbol, body, steps, target.scalar, details, literal)) {
            homes.count = 0;
            if (literal.kind != ir::Arg::Kind::null)
                constants.emplace(fn.symbol, std::move(literal));
        } else
            Emitter(image, homes, target.scalar).method(symbol, body, steps, series, details);
        details.emitted(steps, homes);
        entries.emplace(fn.symbol, std::move(symbol));
    }
    classes.emit(image, target, report);
    partitions.emit(image, report);
    if (utf8)
        emit_utf8(image, report);
}
bool ValueMethods::accepts(const ir::Instruction& op) const {
    return accepts_method(op) && entries.contains(op.args[0].text);
}
void ValueMethods::bind(ir::Instruction& op) const {
    if (!accepts(op))
        return;
    auto& method = op.args[op.target == "hp_function" || op.args[4].kind == K::null ? 4 : 5];
    if (method.kind != ir::Arg::Kind::null)
        throw std::logic_error("occupied temporary value method argument");
    method = ir::Arg::addr(entries.at(op.args[0].text));
    if (op.target == "hp_function") {
        if (auto request = requests.find(op.args[0].text); request != requests.end()) {
            if (op.args[5].kind != K::null)
                throw std::logic_error("occupied request entry argument");
            op.args[5] = Arg::str(request->second);
            op.target = "hp_value_request";
            return;
        }
    }
    op.target = "hp_value_" + op.target.substr(3);
}
} // namespace hap::x64
