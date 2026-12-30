#include "ir/recurrence.hpp"

#include <algorithm>
#include <array>

namespace hap::ir {
std::string_view step_name(StepOp op) {
    constexpr std::string_view names[]{"state",  "input",  "literal", "promote", "bits", "mask", "invert",
                                       "negate", "+",      "-",       "×",       "⌊",    "⌈",    "and",
                                       "or",     "xor",    "=",       "≠",       "<",    "≤",    ">",
                                       "≥",      "assign", "unless",  "yield"};
    return op <= StepOp::yield ? names[unsigned(op)] : "";
}

// The descriptor is copied into the object file next to the call site.
// Text-valued maps return one byte per cell, indexing the literal table.
std::string Recurrence::layout() const {
    const auto tag = shape.encode();
    std::string data;
    for (unsigned i = 0; i < 32; i += 8)
        data.push_back(char((tag >> i) & 255));
    if (record()) {
        data.push_back(char(fields.size()));
        for (const auto& field : fields) {
            data.push_back(char(field.type));
            data.push_back(char(field.name.size()));
            data += field.name;
        }
        return data;
    }
    data.push_back(char(labels.size()));
    for (const auto& text : labels) {
        data.push_back(char(text.size()));
        data += text;
    }
    return data;
}

bool Recurrence::valid() const {
    using S = StepOp;
    const auto map = shape.mapping();
    if (record()) {
        if (map || visible || shape.countdown || fields.size() > max_state_fields ||
            fields[0].type != shape.state || code.size() < 2 * fields.size() + 2)
            return false;
        for (size_t i = 0; i < fields.size(); ++i) {
            const auto& f = fields[i];
            if (f.name.empty() || f.name.size() > 255 || f.name.find('\0') != f.name.npos ||
                !scalar_width(f.type) || (i && f.name <= fields[i - 1].name))
                return false;
        }
    }
    if (map) {
        if (visible || shape.scan || shape.countdown || !word_width(shape.output) ||
            !word_width(shape.input) || shape.input == Scalar::label || shape.state == Scalar::label ||
            (shape.state != Scalar::none && !word_width(shape.state)))
            return false;
    } else if (!scalar_width(shape.state) || !scalar_width(shape.input) ||
               (shape.countdown && (visible || shape.scan || !integer_scalar(shape.input))))
        return false;
    if ((shape.output == Scalar::label) != !labels.empty() || labels.size() > 255 ||
        std::any_of(labels.begin(), labels.end(), [](auto& label) { return label.size() > 255; }))
        return false;
    const unsigned limit = byte_transition() ? max_byte_steps : (record() ? 512u : 192u);
    if (code.size() < 3 || code.size() > limit || code[0].op != S::state || code[0].type != shape.state ||
        code[1].op != S::input || code[1].type != shape.input || code.back().op != S::yield)
        return false;
    std::vector<bool> live(code.size(), true);
    live[0] = shape.state != Scalar::none;
    unsigned guard = 0;
    unsigned assigned = 0;
    for (unsigned i = 0; i < code.size(); ++i) {
        const auto& s = code[i];
        if (s.op > S::yield || (s.op != S::literal && s.bits))
            return false;
        if (assigned && s.op != S::assign && s.op != S::yield)
            return false;
        if (i > 1 && i <= fields.size() && (s.op != S::state || s.type != fields[i - 1].type))
            return false;
        if (s.op <= S::literal) {
            if (s.a || s.b)
                return false;
            if (!i && !live[0])
                continue;
            const auto width = map ? word_width(s.type) : scalar_width(s.type);
            if (!width || (s.type == Scalar::label && s.bits >= labels.size()))
                return false;
            if (i > 1 && i > fields.size() && s.op != S::literal)
                return false;
            if (s.type == Scalar::flag && s.bits > 1)
                return false;
            if (width < 8) {
                unsigned n = 8 * width;
                auto extension = (signed_scalar(s.type) && ((s.bits >> (n - 1)) & 1)) ? (UINT64_MAX >> n) : 0;
                if ((s.bits >> n) != extension)
                    return false;
            }
            continue;
        }
        if (s.a >= i || !live[s.a])
            return false;
        const auto left = code[s.a].type;
        if (s.op == S::assign) {
            if (assigned >= fields.size() || s.b != assigned || s.type != Scalar::none ||
                fields[assigned].type != left)
                return false;
            ++assigned;
            live[i] = false;
        } else if (s.op == S::skip) {
            if (guard || left != Scalar::flag || s.type != Scalar::none || s.b <= i + 1 ||
                s.b >= code.size() || code[s.b - 1].op != S::yield)
                return false;
            guard = i;
            live[i] = false;
        } else if (s.op == S::yield) {
            if (s.type != Scalar::none || left != (map ? shape.output : shape.state) || s.b)
                return false;
            if (assigned != fields.size() || (record() && s.a))
                return false;
            assigned = 0;
            if (guard) {
                if (code[guard].b != i + 1)
                    return false;
                for (auto j = guard; j <= i; ++j)
                    live[j] = false;
                guard = 0;
            } else if (i + 1 != code.size())
                return false;
        } else if (s.op == S::mask) {
            if (s.b || left != Scalar::flag || !integer_scalar(s.type))
                return false;
        } else if (s.op == S::retype) {
            if (!map || s.b || !(integer_scalar(left) || float_word(left)) ||
                !(integer_scalar(s.type) || float_word(s.type)) || word_width(left) != word_width(s.type))
                return false;
        } else if (!scalar_width(left))
            return false;
        else if (step_binary(s.op)) {
            if (s.b >= i || !live[s.b] || left != code[s.b].type)
                return false;
            if (left == Scalar::flag && (s.op < S::band || s.op > S::ne))
                return false;
            if (s.type != (step_condition(s.op) ? Scalar::flag : left))
                return false;
        } else if (s.b)
            return false;
        else if (s.op == S::promote) {
            if (!scalar_promotes(left, s.type))
                return false;
        } else if (s.type != left || (s.op == S::negate && !integer_scalar(left)))
            return false;
    }
    return !guard && !temporaries().empty();
}

std::vector<int> Recurrence::temporaries() const {
    std::vector<unsigned> last(code.size());
    for (unsigned i = 2; i < code.size(); ++i) {
        auto& step = code[i];
        if (step.op == StepOp::literal)
            continue;
        last.at(step.a) = i;
        if (step_binary(step.op))
            last.at(step.b) = i;
    }
    // A single immediate use on the left can take RAX directly. All
    // other live values need a register until their last consumer.
    // Five volatile vector registers and four private Win64 home
    // slots. A transition is a leaf and cannot lose the slots to a call.
    std::array<unsigned, 9> ends{};
    std::vector<int> assigned(code.size(), -1);
    for (unsigned i = 2; i < code.size(); ++i) {
        if (!step_value(code[i].op) || !last[i] ||
            (last[i] == i + 1 && code[i + 1].a == i && (!step_binary(code[i + 1].op) || code[i + 1].b != i)))
            continue;
        const auto free = std::find_if(ends.begin(), ends.end(), [&](unsigned end) { return end <= i; });
        if (free == ends.end())
            return {};
        *free = last[i];
        assigned[i] = int(free - ends.begin());
    }
    return assigned;
}
} // namespace hap::ir
