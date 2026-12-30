#include "x64/value_literals.hpp"
#include "common/recovery_cost.hpp"
#include "common/value_field.hpp"

#include <algorithm>
#include <cstring>

namespace hap::x64::value_code {
using namespace rt::transient;
using K = ir::Arg::Kind;

// Reuse the key stream shared by ordinary small constructors. Both the
// field spellings and any descriptor children live in this same image.
std::string LiteralPool::record(obj::Image& image, Record key, uint16_t recovery) {
    static_assert(sizeof(Node) == 16 && offsetof(Node, data) == 8);
    static_assert(sizeof(Field) == 24 && offsetof(Field, name) == 8 && offsetof(Field, value) == 16);
    auto [place, fresh] = records.try_emplace(std::move(key));
    if (!fresh)
        return place->second;
    const auto& [keys, members] = place->first;
    const auto source = image.string(keys);
    auto& symbol = place->second;
    symbol = "$literal_record_" + std::to_string(records.size());
    auto& bytes = image[obj::Area::data].bytes;
    while (bytes.size() % alignof(Node))
        bytes.push_back(0);
    image.define(symbol, obj::Area::data);
    obj::put32(bytes, static_cast<uint32_t>(Layout::fields) | (uint32_t(recovery) << 16));
    obj::put32(bytes, obj::checked(members.size()));
    image.reference(obj::Area::data, symbol, obj::Fixup::address64, sizeof(Node));
    size_t cursor = 0;
    for (const auto& [name, value] : members) {
        if (keys.size() - cursor < sizeof(Word))
            throw std::logic_error("incomplete literal record key");
        Word code;
        std::memcpy(&code, keys.data() + cursor, sizeof(code));
        auto spelling = cursor;
        cursor += sizeof(Word);
        if (code & full_name) {
            const auto length = field_size(code);
            if (length <= short_name || length > keys.size() - cursor)
                throw std::logic_error("invalid long literal record key");
            spelling = cursor;
            cursor += length;
        } else if (field_size(code) > short_name)
            throw std::logic_error("invalid short literal record key");
        obj::put64(bytes, code);
        image.reference(obj::Area::data, source, obj::Fixup::address64, obj::checked(spelling));
        if (name.empty())
            obj::put64(bytes, value);
        else
            image.reference(obj::Area::data, name, obj::Fixup::address64, obj::checked(value));
    }
    if (cursor != keys.size())
        throw std::logic_error("trailing literal record key");
    return symbol;
}

unsigned LiteralPool::pool_records(obj::Image& image, const ir::Function& fn, Steps& steps) {
    using Mode = Step::Mode;
    auto wide = [](const Step& step) {
        return step.mode == Mode::gather && step.helper == "hp_local_fields";
    };
    if (std::ranges::none_of(steps,
                             [&](const auto& step) { return step.mode == Mode::record || wide(step); }))
        return 0;
    std::vector<const Step*> known(fn.values + 1);
    unsigned folded = 0;
    for (size_t i = 0; i < steps.size(); ++i) {
        auto& step = steps[i];
        const auto id = fn.code[i].result;
        if (!id || step.continuation)
            continue;
        if (step.mode == Mode::constant && step.literal && step.literal != wildcard)
            known.at(id) = &step;
        else if (step.mode == Mode::alias) {
            const auto& arg = step.args[0];
            if (arg.kind == K::address && step.recovery)
                known.at(id) = &step;
            else if (arg.kind == K::value)
                known.at(id) = known.at(arg.id());
        } else if (step.mode == Mode::record || wide(step)) {
            const bool packed = wide(step);
            const auto count = packed ? step.args[2].bits : step.literal;
            const auto& keys = step.args[packed ? 1 : 2];
            if (keys.kind != K::string ||
                (packed ? count < 5 || count > 32 || keys.text.size() < count : !count || count > 4))
                throw std::logic_error("invalid literal record layout");
            Record key;
            auto cost = RecoveryCost::leaf();
            for (size_t j = 0; j < count; ++j) {
                // In a wide constructor the first bytes are still SSA
                // identities. Stack locations are chosen after pooling.
                const auto member = packed                            ? static_cast<uint8_t>(keys.text[j])
                                    : step.member(j).kind == K::value ? step.member(j).id()
                                                                      : 0;
                const auto* child = known.at(member);
                if (!child)
                    break;
                if (child->mode == Mode::constant) {
                    if (!cost.include(RecoveryCost::leaf()))
                        break;
                    key.second.emplace_back("", child->literal);
                } else {
                    if (!cost.include(RecoveryCost::read(child->recovery)))
                        break;
                    const auto& address = child->args[0];
                    key.second.emplace_back(address.text, address.bits);
                }
            }
            if (key.second.size() != count)
                continue;
            key.first = keys.text.substr(packed ? count : 0);
            literal_address(step, record(image, std::move(key), cost.packed()));
            step.recovery = cost.packed();
            known.at(id) = &step;
            ++folded;
        }
    }
    return folded;
}
} // namespace hap::x64::value_code
