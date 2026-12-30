#include "x64/value_bits.hpp"
#include "x64/value_access.hpp"
#include "x64/byte_class.hpp"
#include "common/byte_window.hpp"
#include "common/value_node.hpp"
#include "common/value_field.hpp"
#include "common/value_space.hpp"

namespace hap::x64::value_code {
using namespace rt::transient;
namespace {
constexpr uint32_t arrays = [] {
    static_assert(static_cast<unsigned>(Layout::rows) < 32);
    uint32_t bits = 0;
    for (unsigned i = 0; i <= static_cast<unsigned>(Layout::rows); ++i)
        if (leading_extent(static_cast<Layout>(i)))
            bits |= 1u << i;
    return bits;
}();
constexpr uint8_t layout_byte = static_cast<uint8_t>(int(offsetof(Node, layout)) - int(object_tag));
constexpr uint8_t size_byte = static_cast<uint8_t>(int(offsetof(Node, size)) - int(object_tag));
constexpr uint8_t data_byte = static_cast<uint8_t>(int(offsetof(Node, data)) - int(object_tag));
} // namespace

void Access::static_operand(unsigned reg, const ir::Arg& value) {
    using K = ir::Arg::Kind;
    auto r = reg & 7;
    if (value.kind == K::string || value.kind == K::address) {
        byte(reg >= 8 ? 0x4c : 0x48);
        emit({0x8d, static_cast<uint8_t>(5 | (r << 3))});
        if (value.kind == K::address)
            image.reference(obj::Area::text, value.text, obj::Fixup::rel32, obj::checked(value.bits));
        else
            ref(image.string(value.text));

    } else if (!value.bits) {
        if (reg >= 8)
            byte(0x45);
        byte(0x31);
        byte(0xc0 | (r << 3) | r);
    } else if (value.bits <= UINT32_MAX) {
        if (reg >= 8)
            byte(0x41);
        byte(0xb8 | r);
        word(static_cast<uint32_t>(value.bits));
    } else {
        byte(reg >= 8 ? 0x49 : 0x48);
        byte(0xb8 | r);
        obj::put64(bytes, value.bits);
    }
}

// Construct a short record in one reservation. RCX and RDX hold the
// values, R8 addresses the sorted keys and R9 is the enclosing space.
// Nothing is published or changed before the capacity check.
void Access::record(const Step& step) {
    const auto count = static_cast<unsigned>(step.literal);
    const auto recovery = step.recovery;
    static_assert(offsetof(SpaceState, bytes) == 0 && offsetof(SpaceState, cursor) < 128);
    static_assert(sizeof(Field) == 24 && offsetof(Field, name) == 8 && offsetof(Field, value) == 16);
    static_assert(offsetof(Node, layout) == 0 && sizeof(Node) + 4 * sizeof(Field) <= 127);
    if (!count || count > 4)
        throw std::logic_error("unexpected record width");
    constexpr auto cursor = offsetof(SpaceState, cursor);
    const auto node = static_cast<uint8_t>(count * sizeof(Field));
    const auto needed = static_cast<uint8_t>(node + sizeof(Node));
    emit({0x4d, 0x8b, 0x51, cursor, 0x49, 0x81, 0xfa}); // r10 = cursor
    word(static_cast<uint32_t>(SpaceState::capacity - needed));
    failures.push_back(branch(0x87));                           // ja
    emit({0x49, 0x8d, 0x42, needed, 0x49, 0x89, 0x41, cursor}); // cursor += needed
    emit({0x4d, 0x03, 0x11});                                   // r10 = first field
    // The third and fourth words use volatile registers only until
    // this store. R8 can then hold the base of the shared key list.
    emit({0x49, 0x89, 0x4a, 16}); // rcx
    if (count >= 2)
        emit({0x49, 0x89, 0x52, 40}); // rdx
    if (count >= 3) {
        emit({0x4d, 0x89, 0x42, 64}); // r8
        if (count == 4)
            emit({0x4d, 0x89, 0x5a, 88}); // r11
        emit({0x4c, 0x8d, 0x05});         // lea r8,[rip+keys]
        ref(image.string(step.args[2].text));
    }

    // Resolve each unaligned key and spelling independently at compile
    // time. Every address uses the same base, regardless of earlier lengths.
    auto address = [&](uint8_t opcode, uint8_t reg, size_t offset) {
        if (offset > INT32_MAX)
            throw std::logic_error("record descriptor out of range");
        const auto mode = offset == 0 ? 0u : offset <= 127 ? 1u : 2u;
        emit({static_cast<uint8_t>(reg == 0 ? 0x49 : 0x4d), opcode,
              static_cast<uint8_t>((mode << 6) | ((reg & 7) << 3))});
        if (mode == 1)
            byte(static_cast<uint8_t>(offset));
        if (mode == 2)
            word(static_cast<uint32_t>(offset));
    };
    const auto& names = step.args[2].text;
    std::string_view keys = names;
    for (unsigned i = 0; i < count; ++i) {
        const auto offset = names.size() - keys.size();
        Word code;
        if (keys.size() < sizeof(code))
            throw std::logic_error("missing record key code");
        std::memcpy(&code, keys.data(), sizeof(code));
        keys.remove_prefix(sizeof(code));
        const auto spelling = offset + ((code & full_name) ? sizeof(code) : 0);
        if (code & full_name) {
            if (field_size(code) > keys.size())
                throw std::logic_error("invalid record key length");
            keys.remove_prefix(field_size(code));
        }
        address(0x8b, 0, offset); // mov rax,[r8+offset]
        if (spelling)
            address(0x8d, 11, spelling); // lea r11,[r8+spelling]
        if (i)
            emit({0x49, 0x89, 0x42, static_cast<uint8_t>(i * sizeof(Field))});
        else
            emit({0x49, 0x89, 0x02});
        emit({0x4d, 0x89, static_cast<uint8_t>(spelling ? 0x5a : 0x42),
              static_cast<uint8_t>(i * sizeof(Field) + offsetof(Field, name))});
    }
    if (!keys.empty())
        throw std::logic_error("unexpected record key data");
    emit({0x41, 0xc7, 0x42, node});
    // The same store writes a proved publication cost or zero for an unknown tree.
    word(static_cast<uint32_t>(Layout::fields) | (uint32_t(recovery) << 16));
    emit({0x41, 0xc7, 0x42, static_cast<uint8_t>(node + offsetof(Node, size))});
    word(count);
    emit({0x4d, 0x89, 0x52, static_cast<uint8_t>(node + offsetof(Node, data))});
    emit({0x49, 0x8d, 0x42, static_cast<uint8_t>(node + object_tag)});
}

void Access::receive_inputs() {
    if constexpr (host_call::sysv) {
        emit({0x49, 0x89, 0xc9, 0x49, 0x89, 0xd0}); // r9 = rcx, r8 = rdx
        emit({0x48, 0x89, 0xf2, 0x48, 0x89, 0xf9}); // rdx = rsi, rcx = rdi
    }
}
void Access::send_inputs() {
    if constexpr (host_call::sysv) {
        emit({0x48, 0x89, 0xcf, 0x48, 0x89, 0xd6}); // rdi = rcx, rsi = rdx
        emit({0x4c, 0x89, 0xc2, 0x4c, 0x89, 0xc9}); // rdx = r8, rcx = r9
    }
}

// The base register is either the pinned scratch pointer or RAX. The
// underlying frame stays live for the complete method invocation.
void Access::frame_access(const Step& step, unsigned base) {
    static_assert(sizeof(SpaceState) <= 128);
    if (base != 0 && base != space_reg)
        throw std::logic_error("unexpected frame base");
    const auto low = base & 7;
    const auto extend = [&] {
        if (base >= 8)
            byte(0x41);
    };
    if (step.mode == Step::Mode::self) {
        byte(base >= 8 ? 0x49 : 0x48);
        emit({0x8b, static_cast<uint8_t>(0x40 | low), offsetof(SpaceState, self)});
        emit({0x48, 0x85, 0xc0});
        failures.push_back(branch(0x84));
        return;
    }
    // A child inside an expansion sees one additional parent.
    // Charge just this entry before changing the visible depth.
    const auto compare = static_cast<uint8_t>(0x78 | low);
    if (!step.depth_checked) {
        extend();
        emit({0x81, compare, offsetof(SpaceState, depth)});
        word(rt::call_depth_limit - unsigned(step.in_wrapper));
        failures.push_back(branch(0x83)); // jae
    }
    // Calls remaining is mutable even when the parent depth is fixed.
    extend();
    emit({0x83, compare, offsetof(SpaceState, calls_left), 0});
    failures.push_back(branch(0x84)); // je
    extend();
    emit({0xff, static_cast<uint8_t>(0x48 | low), offsetof(SpaceState, calls_left)});
    if (step.mode == Step::Mode::assert_true) {
        emit({0x48, 0x83, 0xf9, yes});
        failures.push_back(branch(0x85));
        byte(0xb8);
        word(nothing);
    }
}

// The first three bits are part of the word ABI. Do not dereference an
// argument until the tag proves that it is a Node. A scalar text also
// has a byte count, but its leading extent is one. Test the layout before
// loading that count and keep form handling in the full primitive.
void Access::observe(const Step& step) {
    if (step.guarded.kind == Guarded::axis_count) {
        // Only a full value can carry axis names.
        emit({0xf6, 0xc2, mask}); // test dl,7
        const auto full = branch(0x84);
        byte(0xb8);
        word(static_cast<uint32_t>(number_word(0)));
        slow.push_back({&step, {full}, bytes.size()});
        return;
    }
    const auto kind = step.guarded.kind;
    std::vector<size_t> misses;
    if (!step.guarded.known_view()) {
        emit({0x89, 0xd0, 0x24, mask, 0x3c, object_tag}); // (dl & mask) == object_tag
        misses.push_back(branch(0x85));
        if (kind == Guarded::open || kind == Guarded::count || kind == Guarded::utf8_length) {
            auto layout = kind == Guarded::open    ? Layout::box
                          : kind == Guarded::count ? Layout::fields
                                                   : Layout::text;
            emit({0x66, 0x83, 0x7a, layout_byte, static_cast<uint8_t>(layout)});
            misses.push_back(branch(0x85));
        } else {
            emit({0x44, 0x0f, 0xb7, 0x52, layout_byte, 0xb8}); // r10d = layout, eax = array kinds
            // A byte matrix carries its row count in size and its width in
            // a separate descriptor. Neither its rank nor its last dimension
            // is the vector answer.
            constexpr auto vectors = arrays & ~(1u << static_cast<unsigned>(Layout::byte_matrix));
            word(kind == Guarded::rank || (kind == Guarded::size && step.guarded.operand) ? vectors : arrays);
            emit({0x44, 0x0f, 0xa3, 0xd0}); // bt eax,r10d
            misses.push_back(branch(0x83)); // jnc
        }
    }
    if (kind == Guarded::open) {
        emit({0x48, 0x8b, 0x42, data_byte, 0x48, 0x8b, 0x00});
        emit({0x48, 0x85, 0xc0});
        failures.push_back(branch(0x84));
    } else if (kind == Guarded::rank) {
        byte(0xb8);
        word(static_cast<uint32_t>(number_word(1)));
    } else if (kind == Guarded::empty && step.test_only) {
        emit({0x83, 0x7a, size_byte, 0}); // cmp dword ptr [rdx+size],0
    } else if (kind == Guarded::empty) {
        emit({0x31, 0xc0, 0x83, 0x7a, size_byte, 0});
        emit({0x0f, static_cast<uint8_t>(step.args[2].bits ? 0x95 : 0x94), 0xc0});
        emit({0x8d, 0x04, 0xc5});
        word(no);
    } else {
        emit({0x8b, 0x42, size_byte, 0x48, 0x8d, 0x04, 0xc5});
        word(number_tag);
    }
    if (!misses.empty())
        slow.push_back({&step, std::move(misses), bytes.size()});
}

// R10 addresses a field with the correct byte length. Compare exactly
// that many bytes, allowing the last load to overlap the preceding one.
// A mismatch must resume the same search with EAX still counting entries.
void Access::field_spelling(std::string_view key, size_t advance) {
    if (key.size() < 8 || key.size() > 32)
        throw std::logic_error("invalid guarded field name");
    ++extended_reads;
    emit({0x4d, 0x8b, 0x5a, offsetof(Field, name)}); // mov r11,[r10+name]
    if (key.size() >= 16 && !scalar_fields) {
        ++vector_reads;
        // The actual key may be unaligned. The COFF pool provides a
        // separately aligned constant for each SSE2 memory operand.
        auto lanes = [&](unsigned xmm, size_t at) {
            auto lane = key.substr(at, 16);
            emit({0xf3, 0x41, 0x0f, 0x6f, static_cast<uint8_t>(0x43 + 8 * xmm), static_cast<uint8_t>(at)});
            emit({0x66, 0x0f, 0x74, static_cast<uint8_t>(0x05 + 8 * xmm)});
            ref(image.constant(obj::Bytes(lane.begin(), lane.end()), 16));
        };
        lanes(0, 0);
        if (key.size() > 16) {
            lanes(1, key.size() - 16);
            emit({0x66, 0x0f, 0xdb, 0xc1}); // pand xmm0,xmm1
        }
        emit({0x66, 0x44, 0x0f, 0xd7, 0xc0}); // pmovmskb r8d,xmm0
        emit({0x66, 0x41, 0x83, 0xf8, 0xff}); // cmp r8w,0xffff
        resolve(branch(0x85), advance);
        return;
    }
    auto compare = [&](size_t offset) {
        Word literal;
        std::memcpy(&literal, key.data() + offset, sizeof(literal));
        emit({0x49, 0xb8}); // mov r8, literal
        obj::put64(bytes, literal);
        emit({0x4d, 0x39, 0x43, static_cast<uint8_t>(offset)}); // cmp [r11+offset],r8
        resolve(branch(0x85), advance);
    };
    for (size_t i = 0; i + 8 < key.size(); i += 8)
        compare(i);
    compare(key.size() - 8);
}

// Preserve RCX and RDX for the helper when the representation differs.
// A compact row stores the exact spelling of a short name in the first
// word of each field. R10 walks the row and EAX bounds the search.
void Access::member(const Step& step, bool paired) {
    emit({0x89, 0xc8, 0x24, mask, 0x3c, object_tag}); // (cl & mask) == object_tag
    std::vector<size_t> misses{branch(0x85)};
    emit({0x66, 0x83, 0x79, layout_byte, static_cast<uint8_t>(Layout::fields)});
    misses.push_back(branch(0x85));
    // The empty record is the immediate unit, never Layout::fields.
    emit({0x4c, 0x8b, 0x51, data_byte}); // mov r10,[rcx+data]
    const auto size = step.guarded.operand;
    const auto slot = step.field_slot;
    if (size || slot)
        emit({0x8b, 0x41, size_byte}); // a length match can still miss on spelling
    if (slot) {
        // Extra fields move a key to the right of its expected slot.
        // Search that entire suffix, or start at zero on a short record.
        // A key in the skipped prefix still reaches the complete lookup.
        emit({0x83, 0xf8, slot}); // cmp eax,slot
        auto small = branch(0x86);
        emit({0x83, 0xe8, slot}); // sub eax,slot
        const auto offset = static_cast<unsigned>(sizeof(Field) * slot);
        if (offset <= 127)
            emit({0x49, 0x83, 0xc2, static_cast<uint8_t>(offset)});
        else {
            emit({0x49, 0x81, 0xc2});
            word(offset);
        }
        here(small);
    }
    emit({0x49, 0x39, 0x12}); // cmp [r10],rdx
    auto match = branch(0x84);
    if (!size && !slot)
        emit({0x8b, 0x41, size_byte}); // mov eax,[rcx+size]
    const auto advance = bytes.size();
    emit({0xff, 0xc8}); // dec eax; do not read beyond the last field
    const auto absent = branch(0x84);
    emit({0x49, 0x83, 0xc2, sizeof(Field)}); // add r10,stride
    emit({0x49, 0x39, 0x12});                // cmp [r10],rdx
    resolve(branch(0x85), advance);
    here(match);
    if (size)
        field_spelling(step.args[2].text, advance);
    const bool test = step.helper == "hp_local_has";
    if (test) {
        if (paired)
            emit({0x4d, 0x8b, 0x52, offsetof(Field, value)}); // mov r10,[r10+value]
        byte(0xb8);
        word(yes);
    } else {
        emit({0x49, 0x8b, 0x42, offsetof(Field, value)});
        emit({0x48, 0x85, 0xc0});
        failures.push_back(branch(0x84));
    }
    if (step.helper == "hp_local_field") {
        (slot ? misses : failures).push_back(absent);
    } else {
        auto done = branch(0);
        here(absent);
        if (paired) {
            emit({0x41, 0xba}); // mov r10d,nothing
            word(nothing);
        }
        byte(0xb8);
        word(test ? no : nothing);
        here(done);
    }
    slow.push_back({&step, std::move(misses), bytes.size(), paired ? Recovery::paired : Recovery::primitive});
}

// An enumerated name may still refer to the exact record being read.
// The auxiliary index is a one-based offset in words. Check the end
// of the projection against the live cursor before dereferencing it.
void Access::projected(const Step& step) {
    constexpr auto link = static_cast<uint8_t>(offsetof(Node, auxiliary) - object_tag);
    constexpr auto end = sizeof(Projection);
    static_assert(end > sizeof(Word) && end <= 128 && sizeof(Word) == 8);
    emit({0x89, 0xd0, 0x24, mask, 0x3c, object_tag}); // (dl & mask) == object_tag
    std::vector<size_t> misses{branch(0x85)};
    emit({0x66, 0x83, 0x7a, layout_byte, static_cast<uint8_t>(Layout::text)});
    misses.push_back(branch(0x85));
    emit({0x0f, 0xb7, 0x42, link, 0x85, 0xc0}); // movzx eax,word [rdx+link], test eax,eax
    misses.push_back(branch(0x84));
    emit({0x8d, 0x04, 0xc5}); // eax = (eax - 1) * 8 + sizeof(Projection)
    word(end - sizeof(Word));
    emit({0x49, 0x3b, 0x41, offsetof(SpaceState, cursor)});
    misses.push_back(branch(0x87)); // ja
    emit({0x4d, 0x8b, 0x51, offsetof(SpaceState, bytes)});
    emit({0x49, 0x39, 0x4c, 0x02, static_cast<uint8_t>(-static_cast<int>(end))}); // cmp [r10+rax-end],rcx
    misses.push_back(branch(0x85));
    emit({0x49, 0x8b, 0x44, 0x02, static_cast<uint8_t>(int(offsetof(Projection, value)) - int(end))});
    emit({0x48, 0x85, 0xc0});
    failures.push_back(branch(0x84));
    slow.push_back({&step, std::move(misses), bytes.size()});
}

// The descriptor and elements occupy a single aligned read-only
// object. Compare the tagged index with the exclusive limit. The
// unsigned check sends negative ordinals and wide words to the
// existing bracket helper with both original operands intact.
void Access::literal_element(const Step& step) {
    static_assert(sizeof(Node) == 16 && sizeof(Word) == 8);
    auto tag = step.guarded.condition;
    std::vector<size_t> misses;
    if (!tag) {
        emit({0x89, 0xd0, 0x24, mask, 0x3c, number_tag}); // (dl & mask) == number_tag
        misses.push_back(branch(0x85));
        tag = number_tag;
    }
    const unsigned limit = 8u * step.guarded.operand;
    if (limit <= 127)
        emit({0x48, 0x83, 0xfa, static_cast<uint8_t>(limit)});
    else {
        emit({0x48, 0x81, 0xfa});
        word(limit);
    }
    misses.push_back(branch(0x83));
    constexpr uint8_t offset = sizeof(Node) - object_tag;
    switch (static_cast<Layout>(step.guarded.tag)) {
    case Layout::integers:
        emit({0x48, 0x8b, 0x44, 0x11, static_cast<uint8_t>(offset - tag)}); // [rcx+rdx+off]
        break;
    case Layout::strings:
        // The text item, like its parent, is already a tagged Node.
        emit({0x48, 0x8d, 0x44, 0x51, static_cast<uint8_t>(sizeof(Node) - 2 * tag)}); // rcx+2*rdx+off
        break;
    case Layout::indices:
        emit({0x48, 0x89, 0xd0, 0x48, 0xd1, 0xe8});                       // rax=rdx>>1
        emit({0x8b, 0x44, 0x01, static_cast<uint8_t>(offset - tag / 2)}); // eax=[rcx+rax+off]
        emit({0x48, 0x8d, 0x04, 0xc5});
        word(index_tag); // rax=8*rax+index_tag
        break;
    case Layout::flags:
    case Layout::bytes:
        emit({0x48, 0x89, 0xd0, 0x48, 0xc1, 0xe8, 3}); // rax=rdx>>3
        emit({0x0f, 0xb6, 0x44, 0x01, offset});
        emit({0x8d, 0x04, 0xc5});
        static_assert(yes == no + 8);
        word(static_cast<Layout>(step.guarded.tag) == Layout::flags ? no : byte_tag);
        break;
    default:
        throw std::logic_error("unexpected literal vector layout");
    }
    slow.push_back({&step, std::move(misses), bytes.size()});
}

// Guarded positional reads preserve both operands for full indexing.
// Compact text items are full Node descriptors. A byte vector can
// point at borrowed storage or carry its bytes after a pooled header.
void Access::element(const Step& step) {
    static_assert(sizeof(Node) == 16);
    std::vector<size_t> misses;
    const auto view = step.guarded.view;
    const bool words = view == Guarded::View::words || view == Guarded::View::pieces;
    if (!step.guarded.known_view()) {
        emit({0x89, 0xc8, 0x24, mask, 0x3c, object_tag});
        misses.push_back(branch(0x85));
    }
    const auto& key = step.args[1];
    const auto known = key.kind == ir::Arg::Kind::immediate;
    const auto index = known ? number_value(key.bits) : 0;
    const auto small = known && index >= 0 && index < 8;
    if (small) {
        if (index || view != Guarded::View::pieces) {
            emit({0x83, 0x79, size_byte, static_cast<uint8_t>(index)});
            misses.push_back(branch(0x86)); // size <= index
        }
    } else if (known && index < 0 && index >= -127) {
        emit({0x44, 0x8b, 0x51, size_byte, 0x41, 0x83, 0xea, static_cast<uint8_t>(-index)});
        if (index != -1 || view != Guarded::View::pieces)
            misses.push_back(branch(0x82)); // subtraction borrowed
    } else {
        // The helper handles negative dynamic indices and bad bounds.
        emit({0x49, 0x89, 0xd2, 0x49, 0xc1, 0xfa, 3}); // r10 = rdx >> 3
        emit({0x8b, 0x41, size_byte, 0x49, 0x39, 0xc2});
        misses.push_back(branch(0x83));
    }
    emit({0x48, 0x8b, 0x41, data_byte});
    std::optional<size_t> binary, done;
    if (!step.guarded.known_view()) {
        emit({0x66, 0x83, 0x79, layout_byte, static_cast<uint8_t>(Layout::strings)});
        binary = branch(0x85);
    }
    if (view != Guarded::View::bytes) {
        if (small) {
            emit({0x48, 0x83, 0xc0, static_cast<uint8_t>(index * sizeof(Node) + object_tag)});
        } else {
            emit({0x49, 0xc1, 0xe2, 4, 0x4a, 0x8d, 0x44, 0x10, object_tag}); // item + tag
        }
        if (binary) {
            done = branch(0);
            here(*binary);
        }
    }
    if (!words) {
        if (!step.guarded.known_view()) {
            emit({0x66, 0x83, 0x79, layout_byte, static_cast<uint8_t>(Layout::bytes)});
            misses.push_back(branch(0x85));
            emit({0x4c, 0x8d, 0x59, sizeof(Node) - object_tag}); // r11 = inline bytes
            emit({0x48, 0x85, 0xc0, 0x49, 0x0f, 0x44, 0xc3});    // cmovz rax,r11
        }
        if (small)
            emit({0x0f, 0xb6, 0x40, static_cast<uint8_t>(index)});
        else
            emit({0x42, 0x0f, 0xb6, 0x04, 0x10});
        emit({0x8d, 0x04, 0xc5});
        word(byte_tag);
    }
    if (done)
        here(*done);
    if (!misses.empty())
        slow.push_back({&step, std::move(misses), bytes.size()});
}
// A proven view is a node with an explicit data pointer. Other spans
// can use inline storage or require ordinary selection on a mismatch.
std::vector<size_t> Access::check_span(const Guarded& source) {
    if (source.known_view())
        return {};
    emit({0x89, 0xc8, 0x24, mask, 0x3c, object_tag});
    const auto tagged = branch(0x85);
    emit({0x66, 0x83, 0x79, layout_byte, source.tag});
    return {tagged, branch(0x85)};
}
void Access::span_address(const Guarded& source) {
    emit({0x48, 0x8b, 0x41, data_byte});
    if (!source.known_view()) {
        emit({0x4c, 0x8d, 0x51, sizeof(Node) - object_tag});
        emit({0x48, 0x85, 0xc0, 0x49, 0x0f, 0x44, 0xc2}); // cmovz rax,r10
    }
}
// Compare exactly the bytes in the literal. Use one load for a native
// width or two overlapping loads for an intermediate width. The size
// test precedes every data read, including the zero-length case.
void Access::spelling(const Step& step) {
    auto literal = step.guarded;
    const auto n = literal.operand;
    const bool slice = literal.kind == Guarded::byte_slice;
    const auto match = slice ? ByteMatch::read(step.args[2].bits) : ByteMatch{};
    if (n > 16 || (!n && slice))
        throw std::logic_error("oversized literal guard");
    auto misses = check_span(literal);
    emit({0x83, 0x79, size_byte, n});
    if (n) {
        // JB leaves ZF clear on a short source. Exact takes must
        // decline there so ordinary evaluation can diagnose the count.
        auto unequal = branch(slice ? 0x82 : 0x85);
        constexpr auto bytes_at = sizeof(Node) - object_tag;
        span_address(literal);
        if (match.suffix) {
            emit({0x44, 0x8b, 0x51, size_byte});                      // mov r10d,[rcx+size]
            emit({0x4a, 0x8d, 0x44, 0x10, static_cast<uint8_t>(-n)}); // lea rax,[rax+r10-n]
        }
        const auto width = n >= 8 ? 8 : n >= 4 ? 4 : n >= 2 ? 2 : 1;
        auto compare = [&](uint8_t offset) {
            if (width == 2)
                byte(0x66);
            byte(width == 8 ? 0x4c : 0x44);
            byte(width == 1 ? 0x8a : 0x8b);
            emit({0x52, static_cast<uint8_t>(bytes_at + offset)}); // load from literal into r10
            if (width == 2)
                byte(0x66);
            byte(width == 8 ? 0x4c : 0x44);
            byte(width == 1 ? 0x38 : 0x39);
            emit({0x50, offset}); // compare with [rax+offset]
        };
        compare(0);
        if (n != width) {
            auto mismatch = branch(0x85);
            compare(static_cast<uint8_t>(n - width));
            here(mismatch);
        }
        if (slice && !match.clamped)
            misses.push_back(unequal);
        else
            here(unequal);
    }
    if (!step.test_only) {
        emit({0x0f, literal.condition, 0xc0, 0x0f, 0xb6, 0xc0, 0x8d, 0x04, 0xc5});
        word(no);
    }
    if (!misses.empty())
        slow.push_back({&step, std::move(misses), bytes.size()});
}

// Both inputs are known to have the same tag. RAX carries the left
// operand and RDX the right. A range failure resumes ordinary evaluation.
void Access::arithmetic(std::string_view op, uint8_t tag) {
    if (tag == byte_tag) {
        // AND and OR preserve the common tag. XOR clears the low
        // bits, so put the byte tag back before the next observer.
        switch (byte_logic(op)) {
        case ByteLogic::intersect:
            emit({0x21, 0xd0});
            return;
        case ByteLogic::unite:
            emit({0x09, 0xd0});
            return;
        case ByteLogic::toggle:
            emit({0x31, 0xd0, 0x83, 0xc8, byte_tag});
            return;
        case ByteLogic::none:
            break;
        }
    }
    if (op == "hp_local_min" || op == "hp_local_max") {
        emit({0x48, 0x39, 0xd0}); // cmp rax,rdx
        emit({0x48, 0x0f, static_cast<uint8_t>(op == "hp_local_min" ? 0x4f : 0x4c), 0xc2});
        return;
    }
    // Leave one factor of eight in the answer. Then signed overflow
    // tests the range of the encoded word, including for negative products.
    // A dynamic pair has matching tags. Clearing the low three bits
    // has exactly the same effect as subtracting the known tag.
    emit({0x48, 0x83, 0xe2, 0xf8}); // and rdx,-8
    if (op == "hp_local_mul") {
        emit({0x48, 0xc1, 0xf8, 3});    // sar rax,3
        emit({0x48, 0x0f, 0xaf, 0xc2}); // imul rax,rdx
        if (tag != byte_tag)
            failures.push_back(branch(0x80)); // jo
        if (tag)
            emit({0x48, 0x83, 0xc8, tag}); // or rax,tag
        else
            emit({0x83, 0xe1, mask, 0x48, 0x09, 0xc8}); // and ecx,7 / or rax,rcx
    } else {
        if (op != "hp_local_add" && op != "hp_local_sub")
            throw std::logic_error("unknown native scalar step");
        // RAX retains its tag in the sum or difference.
        emit({0x48, static_cast<uint8_t>(op == "hp_local_add" ? 0x01 : 0x29), 0xd0});
        if (tag != byte_tag)
            failures.push_back(branch(0x80));
    }
    if (!tag) {
        // Only a byte needs a narrower result check. Both the tag and
        // the represented sign are still present in the answer.
        emit({0x48, 0x3d}); // cmp rax,byte_word(255)
        word(static_cast<uint32_t>(byte_word(255)));
        auto small = branch(0x86);
        emit({0x89, 0xc1, 0x83, 0xe1, mask, 0x83, 0xf9, byte_tag}); // (eax & 7) == byte_tag
        failures.push_back(branch(0x84));
        here(small);
    } else if (tag == byte_tag) {
        // Unsigned comparison also catches a subtraction below zero.
        emit({0x48, 0x3d}); // cmp rax,byte_word(255)
        word(static_cast<uint32_t>(byte_word(255)));
        failures.push_back(branch(0x87)); // ja
    }
}

// EAX contains a proved byte. Use the same scalar test for a branch
// and for the immediate path of a function that can also take vectors.
void Access::byte_test(const Step& step) {
    const auto& pattern = step.byte_filter->pattern;
    if (step.test_only && (step.condition == 0x84 || step.condition == 0x85)) {
        // The shifted mask never inspects the tag. TEST sets ZF for
        // the branch without untagging or materialising a flag.
        const auto range = std::get<ByteClass>(pattern);
        byte(0xa9);
        word(uint32_t{range.keep} << 3);
        return;
    }
    emit({0xc1, 0xe8, 3}); // shr eax,3
    if (const auto* bits = std::get_if<ByteBitmap>(&pattern)) {
        // The last possible dword read covers bytes 28 through 31.
        emit({0x48, 0x8d, 0x15});
        ref(image.constant(obj::Bytes(bits->begin(), bits->end()), 4));
        emit({0x0f, 0xa3, 0x02}); // bt [rdx],eax
    } else {
        const auto range = std::get<ByteClass>(pattern);
        if (range.keep != 255)
            emit({0x24, range.keep});
        if (range.first)
            emit({0x2c, range.first});
        emit({0x3c, range.length}); // unsigned comparison after wrapping subtraction
    }
    if (!step.test_only) {
        emit({0x19, 0xc0, 0x83, 0xe0, static_cast<uint8_t>(yes ^ no)});
        emit({0x83, 0xc8, static_cast<uint8_t>(no)});
    }
}

void Access::guard(const Step& step) {
    if (step.guarded.kind == Guarded::interval) {
        interval(step);
        return;
    }
    if (step.guarded.kind == Guarded::choices) {
        choices(step);
        return;
    }
    if (step.guarded.kind == Guarded::spelling || step.guarded.kind == Guarded::byte_slice) {
        spelling(step);
        return;
    }
    if (step.guarded.kind == Guarded::projection) {
        projected(step);
        return;
    }
    if (step.guarded.kind == Guarded::literal_element) {
        literal_element(step);
        return;
    }
    if (step.guarded.kind == Guarded::digits || step.guarded.kind == Guarded::digit_query ||
        step.guarded.kind == Guarded::checked_digits) {
        digits(step);
        return;
    }
    if (step.guarded.kind == Guarded::element) {
        element(step);
        return;
    }
    if (step.guarded.kind == Guarded::field) {
        member(step);
        return;
    }
    if (step.guarded.observation()) {
        observe(step);
        return;
    }
    const auto check = step.guarded;
    size_t other;
    if (check.kind == Guarded::truth) {
        // Only the two exact words are flags. Handles may contain an
        // unencoded flag, so keep the full check on a mismatch.
        static_assert(yes == 12 && no == 4);
        emit({0x48, 0x89, 0xc8, 0x48, 0x83, 0xe0, 0xf7}); // mov rax,rcx / and rax,-9
        emit({0x48, 0x83, 0xf8, no});
        other = branch(0x85);
        emit({0xf6, 0xc1, yes ^ no}); // test cl,8
    } else if (check.kind == Guarded::scalar_check) {
        emit({0x89, 0xc8, 0x24, mask, 0x3c, check.tag});
        other = branch(0x85);
        emit({0x48, 0x89, 0xc8});
    } else if (check.kind == Guarded::logical) {
        const bool negate = step.helper == "hp_local_not";
        if (check.operand) {
            // After subtracting no, only 0 and 8 are flags. Combining
            // the two differences cannot hide any invalid bit. Check
            // all 64 bits and leave both arguments intact on a miss.
            static_assert(no == 4 && yes == 12);
            if (check.operand & CallInfo::first) {
                emit({0x48, 0x8d, 0x41, 0xfc}); // lea rax,[rcx-4]
                if (check.operand & CallInfo::second) {
                    emit({0x4c, 0x8d, 0x52, 0xfc}); // lea r10,[rdx-4]
                    emit({0x4c, 0x09, 0xd0});       // or rax,r10
                }
            } else
                emit({0x48, 0x8d, 0x42, 0xfc}); // lea rax,[rdx-4]
            emit({0x48, 0x83, 0xe0, 0xf7});     // and rax,-9
        } else if (negate)
            emit({0xf6, 0xc2, 1}); // test dl,1
        else
            emit({0x89, 0xc8, 0x09, 0xd0, 0xa8, 1}); // (ecx | edx) & 1
        other = branch(0x85);
        if (negate)
            emit({0x89, 0xd0, 0x83, 0xf0, yes ^ no});
        else {
            if (step.helper == "hp_local_and")
                emit({0x89, 0xc8, 0x21, 0xd0});
            else if (check.operand)
                emit({0x89, 0xc8, 0x09, 0xd0});
            if (step.test_only)
                emit({0xa8, yes ^ no}); // test al,8
        }
    } else {
        if (check.pair_guard()) {
            // A register BT selects the low six bits. LEA shifts the
            // untouched right word into place above the left tag.
            static_assert(mask == 7);
            emit({0x89, 0xc8, 0x83, 0xe0, mask}); // mov eax,ecx / and eax,7
            emit({0x8d, 0x04, 0xd0});             // lea eax,[rax+rdx*8]
            const auto accepted = check.kind == Guarded::identity ? Guarded::pairs(Guarded::identity)
                                                                  : Guarded::pairs(Guarded::compare);
            emit({0x49, 0xba}); // mov r10,accepted
            word(static_cast<uint32_t>(accepted));
            word(static_cast<uint32_t>(accepted >> 32));
            emit({0x49, 0x0f, 0xa3, 0xc2}); // bt r10,rax
            other = branch(0x83);           // jnc
        } else if (check.kind == Guarded::identity) {
            // A handle can contain an unencoded primitive. A tagged
            // node, closure or immediate cannot hide another encoding.
            emit({0xf6, static_cast<uint8_t>(0xc0 | check.operand), static_cast<uint8_t>(mask)});
            other = branch(0x84);
        } else {
            emit({0x89, static_cast<uint8_t>(0xc0 | (check.operand << 3)), 0x83, 0xe0,
                  static_cast<uint8_t>(mask)});
            emit({0x3c, check.tag});
            other = branch(0x85);
        }
        if (step.byte_filter) {
            emit({0x89, 0xd0}); // mov eax,edx
            byte_test(step);
        } else if (check.kind == Guarded::arithmetic) {
            // The tag miss branches before changing either input.
            emit({0x48, 0x89, 0xc8}); // mov rax,rcx
            arithmetic(step.helper, check.tag);
        } else {
            if (!step.test_only)
                emit({0x31, 0xc0}); // xor eax,eax before setting the low byte
            emit({0x48, 0x39, static_cast<uint8_t>(check.kind == Guarded::byte_query ? 0xca : 0xd1)});
            if (!step.test_only) {
                emit({0x0f, static_cast<uint8_t>(check.condition + 16), 0xc0});
                emit({0x8d, 0x04, 0xc5});
                word(no);
            }
        }
    }
    slow.push_back({&step, {other}, bytes.size()});
}
} // namespace hap::x64::value_code
