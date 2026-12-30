#include "transform/byte_domain.hpp"

namespace hap::transform {
namespace domain {
// Scalar bytes occupy 0..255. Two additional codes represent true
// and false without allowing implicit numeric conversion.
int evaluate(const ir::Instruction& op, int a, int b) {
    const auto& t = op.target;
    if (t == "hp_number" && op.args[2].text == "u8" && op.args[0].bits < 256)
        return int(op.args[0].bits);
    if (t == "hp_flag" && op.args[0].bits <= 1)
        return flag + int(op.args[0].bits);
    if (t == "hp_guard" && a >= flag)
        return a;
    if (b == missing)
        return missing;
    if (t == "hp_not" && b >= flag)
        return b ^ 1;
    if (t == "hp_bnot" && b < flag)
        return b ^ 255;
    if (a == missing || (a >= flag) != (b >= flag))
        return missing;
    if (t == "hp_same" || t == "hp_equal")
        return flag + (a == b);
    if (t == "hp_ne")
        return flag + (a != b);
    if (a >= flag) {
        if (t == "hp_or")
            return a | b;
        if (t == "hp_and")
            return a & b;
        if (t == "hp_xor")
            return flag + (a ^ b);
        return missing;
    }
    if (t == "hp_lt")
        return flag + (a < b);
    if (t == "hp_gt")
        return flag + (a > b);
    if (t == "hp_le")
        return flag + (a <= b);
    if (t == "hp_ge")
        return flag + (a >= b);
    if (t == "hp_add" && a + b < 256)
        return a + b;
    if (t == "hp_sub" && a >= b)
        return a - b;
    if (t == "hp_mul" && a * b < 256)
        return a * b;
    if (t == "hp_bxor")
        return a ^ b;
    if (t == "hp_band")
        return a & b;
    if (t == "hp_bor")
        return a | b;
    if (t == "hp_min")
        return std::min(a, b);
    if (t == "hp_max")
        return std::max(a, b);
    return missing;
}
} // namespace domain

std::optional<ir::ByteMap> byte_function(const ir::Function& body, const ByteCaptures& captures) {
    struct ScalarMap {
        void reset() {}
        bool other(const ir::Instruction&, int) {
            return false;
        }
        bool append(ir::ByteMap& k, ir::Id, int result) {
            if (result == domain::missing)
                return false;
            const auto mode = result >= domain::flag ? ByteMode::predicate : ByteMode::value;
            if (k.table.empty()) {
                k.mode = mode;
                k.widths = {8};
            } else if (k.mode != mode)
                return false;
            k.table.push_back(static_cast<char>(result & 255));
            return true;
        }
    } proof;
    return domain::prove(body, proof, captures);
}

// A private update can speculate into disjoint storage. If any input
// would fail a checked operation, discard that result and let the old
// loop observe the first failure in its original traversal order.
std::optional<ir::ByteMap> byte_update(const ir::Function& body) {
    using namespace ir;
    if (auto total = byte_function(body))
        return total->mode == ByteMode::value ? total : std::nullopt;
    if (body.code.empty() || body.code.size() > 64 || body.values > 128 ||
        body.code.back().action != Action::finish)
        return {};
    ByteMap k;
    k.mode = ByteMode::guarded;
    k.input_bytes = 1;
    k.widths = {8};
    k.table.resize(512);
    std::array<unsigned, 256> delta{}, constant{};
    std::vector<int> values(body.values + 1);
    for (unsigned input = 0; input < 256; ++input) {
        std::fill(values.begin(), values.end(), domain::missing);
        values[3] = static_cast<int>(input);
        int result = domain::missing;
        auto get = [&](const Arg& arg) {
            return arg.kind == Arg::Kind::value ? values.at(arg.id()) : domain::missing;
        };
        for (auto& op : body.code) {
            if (op.action == Action::finish && &op == &body.code.back()) {
                result = get(op.args[0]);
                break;
            }
            if (op.action != Action::call)
                return {};
            auto n = domain::evaluate(op, get(op.args[0]), get(op.args[1]));
            if (n == domain::missing)
                break;
            values.at(op.result) = n;
        }
        if (result == domain::missing)
            k.table[256 + input] = 1;
        else {
            if (result >= domain::flag)
                return {};
            k.table[input] = static_cast<char>(result);
            ++constant[result];
            ++delta[static_cast<uint8_t>(result - input)];
        }
    }
    const auto offset = std::max_element(delta.begin(), delta.end());
    const auto common = std::max_element(constant.begin(), constant.end());
    if (!*common)
        return {};
    // Invalid lanes are unobservable. Extending the most frequent valid
    // translation across them lets a single vpaddb implement x + c.
    for (int i = 0; i < 256; ++i)
        if (k.table[256 + i])
            k.table[i] = static_cast<char>(*offset > *common ? i + (offset - delta.begin())
                                                             : common - constant.begin());
    return k;
}
} // namespace hap::transform
