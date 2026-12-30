#pragma once

#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace hap {
// A scalar equation can select a field or build a record of unchanged
// inputs. Names are already resolved. Argument 2 is left and 3 is right.
// An empty member reads the argument itself. An empty result name is
// the single-field projection, which returns an array directly.
struct ColumnSource {
    unsigned argument;
    std::string member, result;
};
using ColumnPlan = std::vector<ColumnSource>;

inline std::string encode_columns(const ColumnPlan& fields) {
    std::string out;
    for (auto& f : fields) {
        out.push_back(static_cast<char>(f.argument));
        out.append(f.member).push_back('\0');
        out.append(f.result).push_back('\0');
    }
    return out;
}
inline std::optional<ColumnPlan> decode_columns(std::string_view code) {
    ColumnPlan fields;
    std::set<std::string_view> names;
    while (!code.empty()) {
        const auto side = unsigned(code.front());
        if (side != 2 && side != 3)
            return {};
        code.remove_prefix(1);
        auto n = code.find('\0');
        if (n == code.npos)
            return {};
        const auto from = code.substr(0, n);
        code.remove_prefix(n + 1);
        n = code.find('\0');
        if (n == code.npos)
            return {};
        const auto to = code.substr(0, n);
        code.remove_prefix(n + 1);
        if (!names.insert(to).second || (to.empty() && (from.empty() || !fields.empty() || !code.empty())))
            return {};
        fields.push_back({side, std::string(from), std::string(to)});
    }
    if (fields.empty())
        return {};
    return fields;
}

// A numeric map reads one or two homogeneous columns. The first is the
// right kernel input. An empty field name reads the whole scalar argument.
// This description contains no machine addresses.
struct ColumnRead {
    unsigned argument;
    std::string member;
    bool operator==(const ColumnRead&) const = default;
};
struct ColumnFormula {
    std::string type;
    std::vector<ColumnRead> inputs;
    std::string encode() const {
        std::string out(type);
        for (auto& field : inputs) {
            out.push_back(static_cast<char>(field.argument));
            out.append(field.member).push_back('\0');
        }
        return out;
    }
    static std::optional<ColumnFormula> read(std::string_view code) {
        ColumnFormula formula;
        formula.type = code.substr(0, 3);
        if (formula.type != "i32" && formula.type != "f32" && formula.type != "f64")
            return {};
        code.remove_prefix(3);
        bool has_member = false;
        while (!code.empty()) {
            const auto arg = unsigned(code.front());
            if ((arg != 2 && arg != 3) || formula.inputs.size() >= 2)
                return {};
            code.remove_prefix(1);
            const auto n = code.find('\0');
            if (n == code.npos)
                return {};
            has_member |= n != 0;
            ColumnRead src{arg, std::string(code.substr(0, n))};
            if (!formula.inputs.empty() && src == formula.inputs.front())
                return {};
            formula.inputs.push_back(std::move(src));
            code.remove_prefix(n + 1);
        }
        if (!has_member)
            return {};
        return formula;
    }
};
} // namespace hap
