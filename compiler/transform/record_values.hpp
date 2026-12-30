#pragma once

#include "ir/handles.hpp"
#include "common/names.hpp"

#include <algorithm>
#include <map>
#include <set>

namespace hap::transform {
namespace record_values {
using namespace ir;

// A computed key with a literal text producer can enter the ordinary
// record passes, including reads of whole columns. Validate it upfront
// only to choose the lowering. An invalid key must fail at its original
// use, after evaluation of the corresponding value.
inline size_t literal_names(Function& fn) {
    using K = Arg::Kind;
    if (std::ranges::none_of(fn.code, [](const auto& op) {
            return op.target == "hp_dynamic_field" || op.target == "hp_dynamic_focus" ||
                   op.target == "hp_named_field";
        }))
        return 0;
    const auto count = fn.code.size();
    std::vector<size_t> definitions(fn.values + 1, count), users(fn.values + 1);
    for (size_t i = 0; i < count; ++i) {
        const auto& op = fn.code[i];
        if (op.result)
            definitions.at(op.result) = i;
        for (auto& arg : op.args)
            if (arg.kind == K::value)
                ++users.at(arg.id());
    }
    auto literal = [&](const Arg& key) -> std::string_view {
        if (key.kind != K::value || definitions.at(key.id()) == count)
            return {};
        const auto& op = fn.code[definitions[key.id()]];
        if (op.target != "hp_text" || op.args[0].kind != K::string || op.args[1].kind != K::immediate ||
            op.args[1].bits || !names::field(op.args[0].text))
            return {};
        return op.args[0].text;
    };
    std::vector<bool> removed(count);
    size_t resolved = 0;
    auto resolve = [&](Instruction& op, size_t operand, std::string_view key) {
        const auto original = op.args[operand].id();
        if (!--users[original])
            removed[definitions[original]] = true;
        if (operand == 1)
            op.args[1] = {};
        op.args[2] = Arg::str(std::string(key));
        ++resolved;
    };
    for (auto& op : fn.code) {
        if (op.target == "hp_dynamic_field" || op.target == "hp_dynamic_focus") {
            if (auto key = literal(op.args[1]); !key.empty()) {
                resolve(op, 1, key);
                op.target = op.target == "hp_dynamic_field" ? "hp_field" : "hp_focus";
            }
        } else if (op.target == "hp_record") {
            // hp_with may replace an existing field. Only a wholly
            // private chain of distinct keys can lose duplicate checks.
            std::vector<size_t> chain;
            std::set<std::string_view> names;
            auto id = op.args[0].id();
            while (id && users.at(id) == 1 && definitions.at(id) < count) {
                auto p = definitions[id];
                const auto& item = fn.code[p];
                if (item.target != "hp_named_field")
                    break;
                auto key = literal(item.args[2]);
                if (key.empty() || !names.insert(key).second)
                    break;
                chain.push_back(p);
                id = item.args[0].id();
            }
            if (!id)
                for (auto p : chain) {
                    auto& item = fn.code[p];
                    resolve(item, 2, literal(item.args[2]));
                    item.target = "hp_with";
                }
        }
    }
    if (resolved) {
        std::vector<Instruction> out;
        out.reserve(count);
        for (size_t i = 0; i < count; ++i)
            if (!removed[i])
                out.push_back(std::move(fn.code[i]));
        fn.code = std::move(out);
    }
    return resolved;
}

// Reading an immutable field can fail. The first read must stay at its
// own site. Reuse it only on paths dominated by that successful read.
// Each guarded arm ends in a return, so drop its facts at the label.
inline void share_fields(Function& fn) {
    using Key = std::pair<Id, std::string>;
    std::map<Key, Id> known;
    std::vector<std::vector<Key>> regions(1);
    std::vector<Id> aliases(fn.values + 1);
    std::vector<Instruction> out;
    out.reserve(fn.code.size());
    for (auto& op : fn.code) {
        for (auto& a : op.args)
            if (a.kind == Arg::Kind::value && aliases[a.id()])
                a = Arg::value(aliases[a.id()]);
        if (op.action == Action::jump_if || op.action == Action::jump_unless) {
            regions.emplace_back();
        } else if (op.action == Action::label) {
            for (const auto& k : regions.back())
                known.erase(k);
            regions.pop_back();
        } else if (op.target == "hp_field" && op.args[0].id() > 1) {
            Key k{op.args[0].id(), op.args[2].text};
            auto [it, new_field] = known.emplace(k, op.result);
            if (!new_field) {
                aliases[op.result] = it->second;
                continue;
            }
            regions.back().push_back(std::move(k));
        }
        out.push_back(std::move(op));
    }
    fn.code = std::move(out);
}

// The fields have already been evaluated in source order. A private
// chain with constant names can construct the complete record in one
// call. Sorting the handles lets the runtime use ordered insertion.
// Dynamic names and partial records that escape keep the original path.
inline void construct(Function& fn) {
    if (std::none_of(fn.code.begin(), fn.code.end(),
                     [](auto& op) { return op.target == "hp_field" || op.target == "hp_record"; }))
        return;
    share_fields(fn);
    std::vector<size_t> def(fn.values + 1, fn.code.size());
    std::vector<unsigned> users(fn.values + 1);
    for (size_t i = 0; i < fn.code.size(); ++i) {
        const auto& op = fn.code[i];
        if (op.result)
            def[op.result] = i;
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++users[a.id()];
    }
    std::vector<bool> removed(fn.code.size());
    for (auto& op : fn.code) {
        if (op.target != "hp_record")
            continue;
        auto id = op.args[0].id();
        if (!id) {
            op.target = "hp_unit";
            continue;
        }
        std::array<size_t, 4> chain{};
        size_t n = 0;
        while (id && n < chain.size() && users[id] == 1 && def[id] < fn.code.size()) {
            auto& field = fn.code[def[id]];
            if (field.target != "hp_with" || field.args[2].kind != Arg::Kind::string ||
                field.args[2].text.empty() || field.args[2].text.find('\0') != std::string::npos)
                break;
            chain[n++] = def[id];
            id = field.args[0].id();
        }
        if (id || !n)
            continue;
        auto name = [&](size_t i) -> const std::string& { return fn.code[i].args[2].text; };
        std::sort(chain.begin(), chain.begin() + n, [&](size_t i, size_t j) { return name(i) < name(j); });
        if (std::adjacent_find(chain.begin(), chain.begin() + n,
                               [&](size_t i, size_t j) { return name(i) == name(j); }) != chain.begin() + n)
            continue;
        std::string fields;
        for (size_t i = 0; i < n; ++i) {
            const auto idx = chain[i];
            if (i)
                fields.push_back('\0');
            fields += name(idx);
            op.args[i < 2 ? i : i + 2] = fn.code[idx].args[1];
            removed[idx] = true;
        }
        op.target = "hp_fields_" + std::to_string(n);
        op.args[2] = Arg::str(std::move(fields));
    }
    std::vector<Instruction> out;
    out.reserve(fn.code.size());
    for (size_t i = 0; i < fn.code.size(); ++i)
        if (!removed[i])
            out.push_back(std::move(fn.code[i]));
    fn.code = std::move(out);
}

// On success the condition pointer is itself the payload. On failure
// the existing early return forwards the entire original alternative.
// Only borrow from a source whose lifetime covers this native frame.
inline void tags(Function& fn) {
    if (std::none_of(fn.code.begin(), fn.code.end(), [](auto& op) { return op.target == "hp_tagged"; }))
        return;
    const auto stable = stable_records(fn);
    std::vector<unsigned> uses(fn.values + 1);
    for (const auto& op : fn.code)
        for (const auto& a : op.args)
            if (a.kind == Arg::Kind::value)
                ++uses[a.id()];
    std::vector<Instruction> out;
    out.reserve(fn.code.size());
    for (size_t i = 0; i < fn.code.size(); ++i) {
        auto& tag = fn.code[i];
        if (tag.target == "hp_tagged" && uses[tag.result] == 1 && i + 2 < fn.code.size() &&
            stable[tag.args[0].id()]) {
            auto& test = fn.code[i + 1];
            auto& value = fn.code[i + 2];
            if (test.action == Action::exit_unless && test.args[0].id() == tag.result &&
                test.args[1].id() == tag.args[0].id() && value.target == "hp_expect_tag" &&
                value.args[0].id() == tag.args[0].id() && value.args[2].text == tag.args[2].text) {
                tag.target = "hp_read_tag";
                tag.result = value.result;
                test.args[0] = Arg::value(tag.result);
                out.push_back(std::move(tag));
                out.push_back(std::move(test));
                i += 2;
                continue;
            }
        }
        out.push_back(std::move(tag));
    }
    fn.code = std::move(out);
}
} // namespace record_values
} // namespace hap::transform
