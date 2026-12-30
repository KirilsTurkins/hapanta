#include "x64/value_access.hpp"
#include "common/value_binding.hpp"
#include "common/value_node.hpp"
#include "common/value_space.hpp"
#include <bit>
#include <optional>

namespace hap::x64::value_code {
using namespace rt::transient;

// A proof for one scalar cell does not justify lifting, broadcasting or
// consuming labelled data. A form parameter, in contrast, asks only
// whether the value is a form. A durable handle carries that answer.
void Access::parameter(const Step& step, std::vector<size_t>& other) {
    if (step.proved_form)
        return;
    auto pattern = step.pattern;
    if (paired_pattern(pattern)) {
        // Test the original words before installing the environment.
        // Bit 3 distinguishes yes from no. The full-width comparison
        // excludes every unit, form and unrelated immediate.
        auto check = [&](bool left, ScalarCell cell) {
            if (cell == ScalarCell::flag) {
                static_assert((yes ^ no) == 8 && (no & 8) == 0);
                if (left)
                    emit({0x49, 0x89, 0xd2}); // mov r10,rdx
                else
                    emit({0x4d, 0x89, 0xc2}); // mov r10,r8
                emit({0x49, 0x83, 0xe2, 0xf7, 0x49, 0x83, 0xfa, no});
            } else {
                const auto tag = static_cast<uint8_t>(cell == ScalarCell::integer ? number_tag
                                                      : cell == ScalarCell::byte  ? byte_tag
                                                                                  : fixed_tag);
                if (left)
                    emit({0x41, 0x89, 0xd2}); // mov r10d,edx
                else
                    emit({0x45, 0x89, 0xc2}); // mov r10d,r8d
                emit({0x41, 0x83, 0xe2, mask, 0x41, 0x83, 0xfa, tag});
            }
            other.push_back(branch(0x85));
        };
        check(true, cell_guard(pattern, true));
        check(false, cell_guard(pattern, false));
        return;
    }
    const bool left = pattern == CallPattern::form_left;
    if (left)
        emit({0x41, 0x89, 0xd2}); // mov r10d,edx
    else
        emit({0x45, 0x89, 0xc2}); // mov r10d,r8d
    emit({0x41, 0x83, 0xe2, mask});
    if (left || pattern == CallPattern::form_right) {
        auto tagged = branch(0x85);
        // Only a nonzero, untagged word is a pointer to a V. A
        // temporary record may require a structural check instead.
        static_assert(offsetof(rt::V, form) < 128 && sizeof(bool) == 1);
        if (left)
            emit({0x48, 0x85, 0xd2}); // test rdx,rdx
        else
            emit({0x4d, 0x85, 0xc0}); // test r8,r8
        other.push_back(branch(0x84));
        if (left)
            emit({0x80, 0x7a, offsetof(rt::V, form), 0});
        else
            emit({0x41, 0x80, 0x78, offsetof(rt::V, form), 0});
        other.push_back(branch(0x84));
        auto accepted = branch(0);
        here(tagged);
        // A non-expanded call can ask the full selector. Inside an
        // expansion, a temporary form would otherwise discard the
        // entire caller. Check its structure before charging this entry.
        std::optional<size_t> compound;
        if (step.mode == Step::Mode::guarded_env) {
            emit({0x41, 0x83, 0xfa, object_tag});
            compound = branch(0x84);
        }
        emit({0x41, 0x83, 0xfa, form_tag & mask});
        other.push_back(branch(0x85));
        if (left)
            emit({0x48, 0x83, 0xfa, form_tag}); // cmp rdx,form_tag
        else
            emit({0x49, 0x83, 0xf8, form_tag}); // cmp r8,form_tag
        other.push_back(branch(0x82));
        here(accepted);
        if (compound)
            form_checks.push_back({*compound, bytes.size(), left});
        return;
    }
    const auto tag = static_cast<uint8_t>(pattern == CallPattern::integer ? number_tag : object_tag);
    emit({0x41, 0x83, 0xfa, tag});
    other.push_back(branch(0x85));
    if (tag == object_tag) {
        const auto layout = pattern == CallPattern::text ? Layout::text : Layout::bytes;
        static_assert(offsetof(Node, layout) == 0 && object_tag == 1);
        emit({0x66, 0x41, 0x83, 0x78, 0xff, static_cast<uint8_t>(layout)});
        other.push_back(branch(0x85));
    }
}

void Access::binding_tag(std::vector<size_t>& other) {
    // A wildcard has the same tag as a binding, but no address.
    static_assert(offsetof(Bound, body) >= wildcard && sizeof(Bound) <= 128);
    emit({0x48, 0x83, 0xf9, wildcard});
    other.push_back(branch(0x86)); // jbe
    emit({0x41, 0x89, 0xca, 0x41, 0x83, 0xe2, mask, 0x41, 0x83, 0xfa, wildcard});
    other.push_back(branch(0x85));
}

// The success path inspects a verified capture and a transient byte
// vector. Other representations still use the full selector. On a
// miss RCX and RDX remain intact for the original call.
void Access::predicate(const Step& step, unsigned base) {
    const auto& kernel = step.args[2];
    std::vector<size_t> other;
    binding_tag(other);
    emit({0x48, 0x83, 0x79, offsetof(Bound, body) - wildcard, 0});
    other.push_back(branch(0x85));
    emit({0x4c, 0x8d, 0x15}); // lea r10,[kernel]
    image.reference(obj::Area::text, kernel.text, obj::Fixup::rel32, 0);
    emit({0x4c, 0x39, 0x51, offsetof(Bound, predicate) - wildcard});
    other.push_back(branch(0x85));
    if (step.guarded.view != Guarded::View::bytes) {
        emit({0x41, 0x89, 0xd2, 0x41, 0x83, 0xe2, mask, 0x41, 0x83, 0xfa, object_tag});
        other.push_back(branch(0x85));
        constexpr auto layout = static_cast<uint8_t>(int(offsetof(Node, layout)) - int(object_tag));
        emit({0x66, 0x83, 0x7a, layout, static_cast<uint8_t>(Layout::bytes)});
        other.push_back(branch(0x85));
    }
    // For a known byte descriptor the full helper also declines
    // empty or overlong inputs before it charges this entry.
    emit({0x44, 0x8b, 0x52, offsetof(Node, size) - object_tag, 0x41, 0xff, 0xca});
    emit({0x41, 0x81, 0xfa});
    word(rt::predicate_limit - 1);
    failures.push_back(branch(0x87));
    frame_access(step, base);
    emit({0x48, 0x89, 0xd0}); // mov rax,rdx
    slow.push_back({&step, std::move(other), bytes.size()});
}

// Check the callable and arguments without clobbering RCX (binding)
// or RAX (a possible frame base). Only R10 is scratch here.
void Access::binding(const Step& step, std::vector<size_t>& other) {
    const bool environment = step.helper == "hp_local_inline_env";
    const auto& target = step.args[environment ? 1 : 4];
    if (target.kind != ir::Arg::Kind::address || target.bits)
        throw std::logic_error("invalid bound value target");
    binding_tag(other);
    emit({0x80, 0x79, offsetof(Bound, pattern) - wildcard, static_cast<uint8_t>(step.pattern)});
    other.push_back(branch(0x85));
    if (environment) {
        // RDX already holds the method address for the uncommon closure helper.
        emit({0x48, 0x39, 0x51, offsetof(Bound, body) - wildcard});
    } else {
        emit({0x4c, 0x8d, 0x15}); // lea r10,[target]
        image.reference(obj::Area::text, target.text, obj::Fixup::rel32, 0);
        emit({0x4c, 0x39, 0x51, offsetof(Bound, body) - wildcard});
    }
    other.push_back(branch(0x85));
    if (guarded_pattern(step.pattern))
        parameter(step, other);
}

// An inlined leaf cannot issue a request. A mismatch therefore
// resumes at the same ordinary boundary as any declined primitive.
void Access::inline_entry(const Step& step, unsigned base) {
    if (step.helper == "hp_local_inline_env") {
        // Local and durable closures use the original selector. Both paths
        // charge exactly one entry and require a nonempty environment.
        std::vector<size_t> other;
        binding(step, other);
        frame_access(step, base);
        emit({0x48, 0x8b, 0x41, offsetof(Bound, env) - wildcard});
        emit({0x48, 0x85, 0xc0});
        failures.push_back(branch(0x84));
        slow.push_back({&step, std::move(other), bytes.size()});
    } else if (step.args[0].kind == ir::Arg::Kind::null) {
        parameter(step, failures);
        frame_access(step, base);
    } else {
        binding(step, failures);
        frame_access(step, base);
        emit({0x48, 0x8b, 0x41, offsetof(Bound, env) - wildcard});
    }
}

// The expanded parent spends its budget on entry. Its depth is
// visible only while executing a child, including ordinary selection.
// Every direct call preserves the pinned space pointer.
void Access::change_depth(int delta) {
    constexpr auto offset = offsetof(SpaceState, depth);
    if constexpr (space_reg >= 8)
        byte(0x41);
    switch (delta) {
    case 1:
        emit({0xff, 0x47, offset}); // inc
        break;
    case -1:
        emit({0xff, 0x4f, offset}); // dec
        break;
    case 2:
        emit({0x83, 0x47, offset, 2}); // add
        break;
    case -2:
        emit({0x83, 0x6f, offset, 2}); // sub
        break;
    default:
        throw std::logic_error("unexpected call depth adjustment");
    }
}

// A slow binding can select another equation, lift a scalar cell
// over an array or produce an ordinary handle. Test the returned word,
// including the decline sentinel, without changing RAX or the hot path.
void Access::test_result(Tag tag) {
    if (tag == Tag::unit) {
        emit({0x48, 0x83, 0xf8, nothing}); // cmp rax,nothing
        return;
    }
    if (tag == Tag::flag) {
        static_assert((yes ^ no) == 8 && (no & 8) == 0);
        emit({0x48, 0x89, 0xc1, 0x48, 0x83, 0xe1, 0xf7, 0x48, 0x83, 0xf9, no});
        return;
    }
    const auto code = tag == Tag::integer ? number_tag
                      : tag == Tag::fixed ? fixed_tag
                      : tag == Tag::byte  ? byte_tag
                      : tag == Tag::index ? index_tag
                                          : 0;
    if (!code)
        throw std::logic_error("unexpected scalar result tag");
    emit({0x89, 0xc1, 0x83, 0xe1, mask, 0x83, 0xf9, static_cast<uint8_t>(code)});
}

// The scratch pointer is pinned. The caller has loaded the
// arguments into RDX and R8, and a captured verb into RCX. Only a
// previously emitted single, pure equation can supply the call target.
void Access::direct_call(const Step& step) {
    const auto captured = step.entry == Step::Entry::captured;
    const auto& target = step.args[captured ? 4 : 0];
    if (target.kind != ir::Arg::Kind::address || target.bits)
        throw std::logic_error("invalid direct value target");
    std::vector<size_t> other;
    if (captured) {
        if (step.reuse_selection) {
            // A previous selector miss wrote zero. Only a verified
            // binding supplies an environment and depth proof here.
            emit({0x48, 0x85, 0xc9});
            other.push_back(branch(0x84));
        } else
            binding(step, other);
        emit({0x48, 0x8b, 0x49, offsetof(Bound, env) - wildcard});
    } else {
        emit({0x31, 0xc9});
    }

    frame_access(step, space_reg);
    const int depth = step.in_wrapper ? 2 : 1;
    change_depth(depth);
    // Four arguments leave slots 32 and 40 free on both hosts.
    // A captured child retries here. Even a method that leaves the
    // scratch cursor unchanged can create owned handles in a native
    // primitive. Closed children propagate the decline to their caller.
    const auto storage = step.output.storage;
    if (captured) {
        emit({space_rex, 0x8b, 0x47, offsetof(SpaceState, handles)}); // rax = &arena height
        emit({0x48, 0x8b, 0x00, 0x48, 0x89, 0x44, 0x24, 40});
    }
    if (storage != ReturnStorage::unchanged)
        emit({space_rex, 0x8b, 0x47, offsetof(SpaceState, cursor), 0x48, 0x89, 0x44, 0x24, 32});
    emit({static_cast<uint8_t>(space_reg >= 8 ? 0x4d : 0x49), 0x89, 0xf9}); // r9 = space
    invoke(target.text);
    change_depth(-depth);
    if (storage != ReturnStorage::unchanged)
        emit({0x4c, 0x8b, 0x44, 0x24, 32}); // r8 = child's starting cursor
    if (storage == ReturnStorage::inspect) {
        emit({static_cast<uint8_t>(space_rex | 4), 0x39, 0x47, offsetof(SpaceState, cursor)});
        auto unchanged = branch(0x84);
        emit({static_cast<uint8_t>(space_reg >= 8 ? 0x4c : 0x48), 0x89, 0xf9, 0x48, 0x89,
              0xc2}); // rcx=space, rdx=result
        invoke("hp_local_finish");
        here(unchanged);
    } else if (storage != ReturnStorage::unchanged) {
        // A new record retains all of its backing storage. Every other
        // possible answer, including a declined call, releases the frame.
        size_t keep = 0;
        if (storage == ReturnStorage::records) {
            emit({0x89, 0xc1, 0x83, 0xe1, mask, 0x83, 0xf9, object_tag});
            keep = branch(0x84);
        } else if (storage == ReturnStorage::mixed_records) {
            // The only object results are linked constants and fresh
            // records. One mask on (answer - tag - scratch base) proves
            // both the tag and membership in the scratch allocation.
            constexpr Word outside = ~(SpaceState::capacity - 1) | mask;
            static_assert(std::has_single_bit(SpaceState::capacity) &&
                          SpaceState::capacity <= (Word{1} << 31));
            static_assert(object_tag == 1 && offsetof(SpaceState, bytes) == 0);
            emit({0x48, 0x8d, 0x48, 0xff}); // lea rcx,[rax-1]
            emit({space_rex, 0x2b, 0x0f});  // sub rcx,[space]
            emit({0x48, 0xf7, 0xc1});       // test rcx,sign-extended imm32
            word(static_cast<uint32_t>(outside));
            keep = branch(0x84);
        }
        emit({static_cast<uint8_t>(space_rex | 4), 0x89, 0x47, offsetof(SpaceState, cursor)});
        if (keep)
            here(keep);
    }
    emit({0x48, 0x85, 0xc0});
    auto declined = branch(0x84);
    if (!captured) {
        failures.push_back(declined);
        return;
    }
    // A binding mismatch hasn't entered anything. A declined body
    // consumed one call already and can only take the ordinary path.
    slow.push_back({&step, std::move(other), bytes.size()});
    slow.push_back({&step, {declined}, bytes.size(), Recovery::complete});
}
} // namespace hap::x64::value_code
