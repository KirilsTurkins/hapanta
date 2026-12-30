#pragma once
#include "transform/analysis.hpp"
#include "transform/selection.hpp"
#include "ir/byte_set.hpp"

namespace hap::transform::loops::octets {
using namespace equations;
using Mask = ir::ByteSet;
template <class InputCheck> Mask predicate(Node n, unsigned& budget, InputCheck&& source) {
    require(++budget <= 256);
    if (n.is("hp_not"))
        return ~predicate(plain(n, "hp_not"), budget, source);
    if (n.is("hp_and") || n.is("hp_or")) {
        require(n[0] && n[1] && n.label().empty());
        auto a = predicate(n[0], budget, source), b = predicate(n[1], budget, source);
        return n.is("hp_and") ? a & b : a | b;
    }
    if (n.is("hp_member")) {
        source(n[0]);
        auto values = n[1];
        if (values.is("hp_text") && values.op().args[1].bits == 2)
            return ir::byte_members(values.op().args[0].text);
        require(values.is("hp_array_literal") && values.label() == "u8");
        auto& data = values.op().args[0].text;
        uint64_t count;
        require(data.size() >= 9 && data[0] == 1);
        std::memcpy(&count, data.data() + 1, 8);
        require(count == data.size() - 9);
        return ir::byte_members(std::string_view(data).substr(9));
    }
    auto x = n[0], k = n[1];
    bool swap = x.is("hp_number");
    if (swap)
        std::swap(x, k);
    source(x);
    require(k.is("hp_number") && k.label() == "u8" && k.op().args[0].bits < 256);
    auto check = hap::transform::predicate(n.op().target, swap);
    if (!check)
        throw Decline{};
    return ir::byte_test(*check, static_cast<uint8_t>(k.op().args[0].bits));
}
} // namespace hap::transform::loops::octets
