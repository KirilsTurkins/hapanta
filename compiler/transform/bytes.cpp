#include "transform/bytes.hpp"
#include "transform/packing.hpp"

#include <bit>
#include <cstring>

namespace hap::transform {
namespace {
using namespace ir;
bool literal_vector(const Instruction& op, std::string_view type, size_t size) {
    if (op.target != "hp_array_literal" || op.args[2].text != type)
        return false;
    const auto& raw = op.args[0].text;
    if (raw.size() < 9 || raw[0] != 1)
        return false;
    uint64_t count;
    std::memcpy(&count, raw.data() + 1, sizeof(count));
    return count == (raw.size() - 9) / size && (raw.size() - 9) % size == 0;
}

// An explicit exact decode before a radix is optional for fixed digits.
// Reject any different producer, including a widening of another input.
bool digits_from(const Instruction& op, Id input) {
    return op.target == "hp_widen" && op.args[0].kind == Arg::Kind::null &&
           op.args[1].kind == Arg::Kind::value && op.args[1].id() == input;
}
std::optional<ByteMap> pack_digits(const ir::Function& body) {
    // When every ⊤ result is a byte, all checked conversions succeed.
    // The original cell still handles an input digit outside its base.
    const PackedBody filtered(body);
    const auto code = filtered.code;
    if (code.size() < 7 || code.size() > 9 || code.back().action != Action::finish)
        return {};
    for (size_t i = 0; i + 1 < code.size(); ++i)
        if (code[i].action != Action::call)
            return {};
    const size_t first = digits_from(code[0], 3) ? 1 : 0;
    const auto count = packed_value(code, first + 4);
    if (!count || first + 4 + count + 2 != code.size())
        return {};
    const auto input = first ? code[0].result : Id{3};
    const auto& base = code[first];
    const auto& decode = code[first + 1];
    const auto& radices = code[first + 2];
    const auto& encode = code[first + 3];
    const auto& type = code[first + 4];
    const auto& convert = code[first + 5];

    if (base.target != "hp_number" || base.args[2].text != "ℤ" || decode.target != "hp_decode" ||
        decode.args[0].id() != base.result || decode.args[1].id() != input ||
        !literal_vector(radices, "ℤ", 8) || encode.target != "hp_encode" ||
        encode.args[0].id() != radices.result || encode.args[1].id() != decode.result ||
        type.target != "hp_form" || type.args[0].text != "u8" || convert.args[1].id() != encode.result ||
        code.back().args[0].id() != code[code.size() - 2].result)
        return {};
    ByteMap k;
    k.mode = ByteMode::digits;
    for (unsigned w = 1; w <= 8; ++w)
        if (base.args[1].text == std::to_string(1u << w))
            k.digit_bits = w;
    const auto& raw = radices.args[0].text;
    if (!k.digit_bits || raw.size() > 9 + 8 * 8)
        return {};
    for (size_t i = 9; i < raw.size(); i += 8) {
        uint64_t radix;
        std::memcpy(&radix, raw.data() + i, 8);
        if (radix != 256)
            return {};
        k.widths.push_back(8);
    }
    k.input_bytes = static_cast<unsigned>(k.widths.size() * 8) / k.digit_bits;
    if (!k.valid())
        return {};
    return k;
}
} // namespace

// Prove every instruction in the cell body. A capture, a second use,
// a different radix, a potentially out-of-range lookup, or an extra
// observable operation leaves the original call and its diagnostics intact.
std::optional<ir::ByteMap> byte_map(const ir::Function& body) {
    const auto& ops = body.code;
    if ((ops.size() != 8 && ops.size() != 7) || ops.back().action != Action::finish)
        return {};
    for (size_t i = 0; i + 1 < ops.size(); ++i)
        if (ops[i].action != Action::call)
            return {};
    const auto& table = ops[0];
    const auto first = ops.size() - 6;
    if (first == 2 && !digits_from(ops[1], 3))
        return {};
    const auto input = first == 2 ? ops[1].result : Id{3};
    const auto& base = ops[first];
    const auto& decode = ops[first + 1];
    const auto& digits = ops[first + 2];
    const auto& encode = ops[first + 3];
    if (base.target != "hp_number" || base.args[1].text != "256" || base.args[2].text != "ℤ" ||
        decode.target != "hp_decode" || decode.args[0].id() != base.result || decode.args[1].id() != input ||
        !literal_vector(digits, "ℤ", 8) || encode.target != "hp_encode" ||
        encode.args[0].id() != digits.result || encode.args[1].id() != decode.result)
        return {};
    const auto& pick = ops[first + 4];
    if (pick.target != "hp_select" || pick.args[0].id() != table.result ||
        pick.args[1].id() != encode.result || !pick.args[2].text.empty() ||
        ops.back().args[0].id() != pick.result)
        return {};
    ByteMap map;
    if (table.target == "hp_text" && table.args[1].bits == 2)
        map.table = table.args[0].text;
    else if (literal_vector(table, "u8", 1))
        map.table = table.args[0].text.substr(9);
    else
        return {};
    const auto& raw = digits.args[0].text;
    if (raw.size() > 9 + 8 * 64)
        return {};
    unsigned bits = 0;
    for (size_t i = 9; i < raw.size(); i += 8) {
        uint64_t radix;
        std::memcpy(&radix, raw.data() + i, 8);
        if (!std::has_single_bit(radix) || radix < 2 || radix > 256)
            return {};
        auto width = static_cast<uint8_t>(std::countr_zero(radix));
        bits += width;
        map.widths.push_back(width);
    }
    map.input_bytes = bits / 8;
    if (!map.valid())
        return {};
    return map;
}

// A fixed positional cell exposes the same transformation to applications
// and object-only callers. Named ports, symbolic lengths and contracts
// must continue through normal pattern selection.
bool byte_cell(const Stmt& s) {
    if (s.kind != Statement::equation || s.effect || s.left || !s.right || s.right->kind != Syntax::call ||
        s.right->args[0]->text != "∷" || !s.right->args[1] || s.right->args[1]->kind != Syntax::name)
        return false;
    const auto& t = s.right->args[2];
    if (t->kind == Syntax::name)
        return t->text == "u8";
    return t->kind == Syntax::bracket && t->labels.size() == 1 && t->labels[0].empty() &&
           t->args[0]->kind == Syntax::name && t->args[0]->text == "u8" && t->args[1] &&
           t->args[1]->kind == Syntax::number;
}
std::optional<ir::ByteMap> typed_byte_map(const Stmt& s, const ir::Function& body,
                                          const ByteCaptures& captures) {
    if (!byte_cell(s))
        return {};
    const auto& t = s.right->args[2];
    if (t->kind == Syntax::name)
        return byte_function(body, captures);
    auto k = byte_map(body);
    if (!k)
        k = pack_digits(body);
    if (k && std::to_string(k->input_bytes) != t->args[1]->text)
        return {};
    return k;
}
} // namespace hap::transform
