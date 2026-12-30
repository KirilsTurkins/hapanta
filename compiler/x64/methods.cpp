#include "x64/methods.hpp"
#include "object/image.hpp"
#include "ir/specialization.hpp"
#include "common/integer_slot.hpp"

#include <algorithm>

namespace hap::x64 {
namespace {
// A read-only method descriptor starts with a relative relocation
// to its kernel. It contains neither compiler pointers nor live data.
obj::Bytes& header(obj::Image& image, const std::string& symbol, const std::string& kernel,
                   rt::ScalarEntry entry) {
    auto& data = image[obj::Area::data].bytes;
    while (data.size() % 4)
        data.push_back(0);
    image.define(symbol, obj::Area::data);
    image.reference(obj::Area::data, kernel, obj::Fixup::rel32);
    data.push_back(uint8_t(entry));
    return data;
}

// Name order allows a single walk over several fields in a record.
bool columns(const ir::LoopPlan& plan) {
    using Type = loop::Element;
    const auto type = plan.outputs.front().type;
    if (!plan.work.empty() || (type != Type::integer && type != Type::i32))
        return false;
    std::set<std::string_view> names;
    for (const auto& x : plan.inputs) {
        if (x.source.base != 3 || x.source.field.empty() || !names.insert(x.source.field).second)
            return false;
        if (x.type == Type::integer ? x.rank != 0 : x.rank != 1)
            return false;
    }
    return true;
}

bool descriptor(obj::Image& image, const std::string& symbol, const ir::Specialization& plan) {
    if (std::holds_alternative<ir::Statistics>(plan.kernel)) {
        auto& data = header(image, symbol, plan.symbol, rt::ScalarEntry::statistics);
        obj::put64(data, plan.layout());
        const auto projections = plan.metadata();
        data.insert(data.end(), projections.begin(), projections.end());
        return false;
    }
    const auto& loop = std::get<ir::LoopPlan>(plan.kernel);
    const auto flat = columns(loop);
    auto& data = header(image, symbol, plan.symbol, flat ? rt::ScalarEntry::columns : rt::ScalarEntry::loop);
    data.push_back(uint8_t(loop.inputs.size()));
    data.push_back(uint8_t(loop.outputs.front().type));
    data.push_back(uint8_t(loop.work.size()));
    std::vector<unsigned> order;
    for (unsigned j = 0; j < loop.inputs.size(); ++j)
        order.push_back(j);
    std::ranges::sort(order, [&](auto a, auto b) {
        auto& x = loop.inputs[a].source;
        auto& y = loop.inputs[b].source;
        return x.base == y.base ? x.field < y.field : x.base < y.base;
    });
    for (auto index : order) {
        const auto& column = loop.inputs[index];
        data.push_back(uint8_t(index));
        data.push_back(uint8_t(column.source.base));
        data.push_back(uint8_t(column.source.field.size()));
        data.push_back(uint8_t(unsigned(column.type) | (column.rank << 6)));
        data.insert(data.end(), column.source.field.begin(), column.source.field.end());
    }
    const auto storage = loop.storage();
    data.insert(data.end(), storage.begin(), storage.end());
    return flat;
}
bool scalar(const ir::LoopPlan& loop) {
    if (loop.outputs.size() != 1 || loop.format.columns || loop.recursive)
        return false;
    const auto& result = loop.outputs.front();
    if (result.space != loop::port_limit || !result.name.empty() || !result.parents.empty())
        return false;
    return std::ranges::all_of(loop.inputs, [](const auto& x) { return x.source.field.size() <= 255; });
}
bool formal(const ir::Arg& a, unsigned id) {
    return a.kind == ir::Arg::Kind::value && a.id() == id;
}

// A complete sum may already have been lowered to a checked kernel.
// Accept only a single i32 vector projection with an anonymous axis.
// No prefix, fault, additional check or instruction can be skipped.
bool moments_method(obj::Image& image, const ir::Function& fn, const std::set<std::string>& moments,
                    const std::string& entry) {
    const auto& code = fn.code;
    const auto n = code.size();
    if (n < 5 || n > 7 || code.back().action != ir::Action::finish)
        return false;
    for (size_t i = 0; i + 1 < n; ++i)
        if (code[i].action != ir::Action::call)
            return false;
    const auto& base = code[0];
    const auto& dim = code[1];
    if (base.target != "hp_form" || base.args[0].text != "i32" || dim.target != "hp_dimension" ||
        !formal(dim.args[0], base.result) || dim.args[1].kind != ir::Arg::Kind::null ||
        dim.args[2].text != ":")
        return false;
    size_t i = 2;
    ir::Input source;
    unsigned value = 0;
    if (code[i].target == "hp_read_field" || code[i].target == "hp_field") {
        const auto& field = code[i++];
        source = {field.args[0].id(), field.args[2].text};
        if (source.field.empty())
            return false;
        value = field.result;
    } else {
        source.base = code[i].args[0].id();
        value = source.base;
    }
    const auto& check = code[i++];
    if (!source.valid() || check.target != "hp_check" || !formal(check.args[0], value) ||
        !formal(check.args[1], dim.result))
        return false;
    const auto& sum = code[i++];
    if ((sum.target != "hp_dense_checked_sum_i32" && sum.target != "hp_chain_sum_i32") ||
        sum.args[0].kind != ir::Arg::Kind::null || !formal(sum.args[1], check.result) ||
        !moments.contains(sum.args[2].text))
        return false;
    auto answer = sum.result;
    if (i < n - 1 && code[i].target == "hp_retire" && formal(code[i].args[0], answer))
        answer = code[i++].result;
    if (i != n - 1 || !formal(code.back().args[0], answer))
        return false;
    auto& data = header(image, entry, sum.args[2].text + "$moments", rt::ScalarEntry::moments);
    const auto projection = source.encode();
    data.insert(data.end(), projection.begin(), projection.end());
    return true;
}
} // namespace

Methods::Methods(obj::Image& image, const ir::Program& program, const std::set<std::string>& moments,
                 Report& report) {
    if (!program.optimized)
        return;
    std::map<std::string, const ir::Specialization*, std::less<>> methods;
    for (auto& plan : program.specializations) {
        const auto* loop = std::get_if<ir::LoopPlan>(&plan->kernel);
        if ((loop && scalar(*loop)) || std::holds_alternative<ir::Statistics>(plan->kernel))
            methods.emplace(plan->symbol, plan.get());
    }
    for (const auto& fn : program.functions) {
        if (fn.visible || fn.code.size() < 3)
            continue;
        if (moments_method(image, fn, moments, fn.symbol + "$scalar")) {
            entries.emplace(fn.symbol, fn.symbol + "$scalar");
            report.details.push_back(fn.title + "  bounded sum method over borrowed argument");
            continue;
        }
        const auto& call = fn.code.front();
        const auto& exit = fn.code[1];
        // Never skip an earlier operation, including setup, validation,
        // inspection by the debugger or materialization of a capture.
        if (call.action != ir::Action::call || call.args[2].kind != ir::Arg::Kind::address ||
            !formal(call.args[1], 3) || exit.action != ir::Action::exit_if ||
            !formal(exit.args[0], call.result) || !formal(exit.args[1], call.result))
            continue;
        auto found = methods.find(call.args[2].text);
        if (found == methods.end() || call.target != found->second->entry())
            continue;
        const auto& plan = *found->second;
        if (plan.dyad() ? !formal(call.args[0], 2) : call.args[0].kind != ir::Arg::Kind::null)
            continue;
        auto entry = plan.symbol + "$scalar";
        const auto flat = descriptor(image, entry, plan);
        entries.emplace(fn.symbol, entry);
        report.details.push_back(fn.title + "  scalar method over borrowed arguments" +
                                 (flat ? ", direct column arguments" : ""));
    }
}
bool Methods::accepts(const ir::Instruction& op) const {
    return op.action == ir::Action::call && op.args[0].kind == ir::Arg::Kind::address &&
           (op.target == "hp_rule_p" || op.target == "hp_rule_pp") && entries.contains(op.args[0].text);
}
void Methods::bind(ir::Instruction& op) const {
    if (!accepts(op))
        return;
    auto& method = op.args[op.target == "hp_rule_p" ? 4 : 5];
    if (method.kind != ir::Arg::Kind::null)
        throw std::logic_error("occupied scalar method argument");
    method = ir::Arg::addr(entries.at(op.args[0].text));
    op.target = op.target == "hp_rule_p" ? "hp_scalar_rule_p" : "hp_scalar_rule_pp";
}
} // namespace hap::x64
