#include "x64/values.hpp"
#include "x64/value_plan.hpp"
#include "common/literal_index.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <set>

namespace hap::x64 {
namespace {
using namespace ir;
using K = Arg::Kind;
using rt::LiteralIndex;

// Follow only the SSA chain assembling these exact equations. Their
// bodies can still capture values or fail. Only dispatch is specialized.
struct Family {
    std::vector<uint64_t> numbers;
    std::vector<std::string_view> texts;
    std::vector<const Instruction*> rules;

    size_t size() const {
        return numbers.size() + texts.size();
    }
    bool append(const Instruction* value) {
        if (!value || size() >= 512)
            return false;
        if (value->target == "hp_text" && !value->args[1].bits && value->args[0].kind == K::string &&
            value->args[0].text.find('\0') == std::string::npos && numbers.empty()) {
            texts.push_back(value->args[0].text);
            return true;
        }
        if (value->target == "hp_number" && texts.empty())
            if (auto word = value_code::immediate_literal(*value)) {
                numbers.push_back(word);
                return true;
            }
        return false;
    }

    bool collect(const Instruction& last, std::span<const Instruction* const> definitions) {
        auto source = [&](const Arg& a) -> const Instruction* {
            return a.kind == K::value ? definitions[a.id()] : nullptr;
        };
        auto rule = [&](const Instruction* op) {
            if (!op || (op->target != "hp_rule_p" && op->target != "hp_rule_literal") ||
                !append(source(op->args[2])))
                return false;
            rules.push_back(op);
            return true;
        };
        auto step = &last;
        while (step && step->target == "hp_extend") {
            if (!rule(source(step->args[1])))
                return false;
            step = source(step->args[0]);
        }
        if (!rule(step) || size() < 4)
            return false;
        std::reverse(rules.begin(), rules.end());
        // Never resolve an ambiguous family to its first declaration.
        if (!texts.empty()) {
            std::reverse(texts.begin(), texts.end());
            return std::set<std::string_view>(texts.begin(), texts.end()).size() == size();
        }
        std::reverse(numbers.begin(), numbers.end());
        return std::set<uint64_t>(numbers.begin(), numbers.end()).size() == size();
    }
};

struct Candidate {
    LiteralIndex plan{};
    std::vector<uint16_t> slots;
    size_t cost = 0;

    // Bounded linear probing keeps collisions correct and rules out
    // unbounded searches on unrelated inputs. Stop at four candidates.
    bool place(const Family& keys) {
        cost = 0;
        plan.probes = 0;
        slots.assign(static_cast<size_t>(plan.mask) + 1, 0);
        for (size_t i = 0; i < keys.size(); ++i) {
            const auto token =
                (plan.flags & LiteralIndex::text) ? plan.token(keys.texts[i]) : keys.numbers[i];
            auto slot = plan.bucket(token);
            uint8_t probes = 1;
            while (slots[slot]) {
                if (probes == 4)
                    return false;
                slot = (slot + 1) & plan.mask;
                ++probes;
            }
            slots[slot] = static_cast<uint16_t>(i + 1);
            plan.probes = std::max(plan.probes, probes);
            cost += probes;
        }
        return true;
    }

    obj::Bytes encode() const {
        obj::Bytes result(plan.bytes());
        std::memcpy(result.data(), &plan, sizeof(plan));
        std::memcpy(result.data() + sizeof(plan), slots.data(), result.size() - sizeof(plan));
        return result;
    }
    // Address results use the same linker relocations and immutable
    // nodes as the original leaf, including a possible interior offset.
    std::string with_results(obj::Image& image, std::span<const Arg> answers) {
        plan.flags |= LiteralIndex::results;
        auto& bytes = image[obj::Area::data].bytes;
        while (bytes.size() % alignof(LiteralIndex))
            bytes.push_back(0);
        const auto symbol = "$literal_results_" + std::to_string(bytes.size());
        image.define(symbol, obj::Area::data);
        auto data = encode();
        bytes.insert(bytes.end(), data.begin(), data.end());
        for (const auto& value : answers) {
            if (value.kind == K::address)
                image.reference(obj::Area::data, value.text, obj::Fixup::address64,
                                static_cast<uint32_t>(value.bits));
            else
                obj::put64(bytes, value.bits);
        }
        return symbol;
    }
};

size_t budget(Target target) {
    return std::clamp<size_t>(target.l1_data_bytes / 8, 1024, 8192);
}

Candidate layout(const Family& keys, Target target) {
    Candidate best, trial;
    auto& plan = trial.plan;
    plan.count = static_cast<uint16_t>(keys.size());
    plan.flags = keys.texts.empty() ? 0 : LiteralIndex::text;
    const auto limit = budget(target);
    const auto width = std::bit_ceil(keys.size() * 2);
    for (auto n : {width, width * 2}) {
        if (sizeof(plan) + n * sizeof(uint16_t) > limit)
            break;
        plan.mask = static_cast<uint16_t>(n - 1);
        plan.shift = static_cast<uint8_t>(64 - std::countr_zero(n));
        for (unsigned attempt = 0; attempt < 32; ++attempt) {
            plan.scale = 0x9e3779b97f4a7c15ULL * (2 * attempt + 1);
            plan.offset = static_cast<uint8_t>((attempt % 8) * 4);
            if (!trial.place(keys))
                continue;
            if (trial.cost == keys.size())
                return trial;
            if (best.slots.empty() || trial.cost < best.cost)
                best = trial;
        }
    }
    return best;
}
} // namespace

void ValueMethods::bind_literal_indices(obj::Image& image, Function& fn, Target target,
                                        Report& report) const {
    std::vector<const Instruction*> definitions(fn.values + 1);
    std::vector<bool> continued(fn.values + 1);
    for (const auto& op : fn.code) {
        if (op.action == Action::call && op.result)
            definitions.at(op.result) = &op;
        if (op.target == "hp_extend" && op.args[0].kind == K::value)
            continued.at(op.args[0].id()) = true;
    }
    for (auto& op : fn.code) {
        if (op.action != Action::call || op.target != "hp_extend" || continued.at(op.result) ||
            op.args[2].kind != K::null)
            continue;
        Family family;
        if (!family.collect(op, definitions))
            continue;
        auto found = layout(family, target);
        if (found.slots.empty())
            continue;
        op.target = "hp_extend_indexed";
        std::vector<Arg> answers;
        if (found.plan.bytes() + family.size() * sizeof(uint64_t) <= budget(target))
            for (const auto* rule : family.rules) {
                if (rule->args[0].kind != K::address || rule->args[0].bits || rule->args[1].kind != K::null)
                    break;
                auto result = constants.find(rule->args[0].text);
                if (result == constants.end())
                    break;
                answers.push_back(result->second);
            }
        if (answers.size() == family.size()) {
            op.args[2] = Arg::addr(found.with_results(image, answers));
            report.details.push_back(fn.title +
                                     "  indexed literal results=" + std::to_string(answers.size()) +
                                     ((found.plan.flags & LiteralIndex::text) ? " text" : " integer"));
        } else
            op.args[2] = Arg::addr(image.constant(found.encode(), alignof(LiteralIndex)));
        report.details.push_back(fn.title + "  indexed literal equations=" + std::to_string(family.size()) +
                                 ((found.plan.flags & LiteralIndex::text) ? " text" : " integer") +
                                 " slots=" + std::to_string(found.slots.size()) +
                                 " probes=" + std::to_string(found.plan.probes));
    }
}
} // namespace hap::x64
