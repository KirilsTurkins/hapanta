#include "array/array.hpp"
#include "array/index.hpp"
#include "core/columns.hpp"
#include "core/restart.hpp"

#include <algorithm>
#include <unordered_set>

namespace hap::rt {
namespace {
[[noreturn]] void mismatch() {
    throw std::invalid_argument("update must preserve the selected shape and form");
}

// Check for conflicting destinations before transferring storage. A range
// and most gathers are ordered, and need no auxiliary table at all.
void distinct(const std::vector<size_t>& indices, size_t length) {
    if (std::adjacent_find(indices.begin(), indices.end(), std::greater_equal<size_t>{}) == indices.end())
        return;
    if (indices.size() > length / 32) {
        std::vector<uint64_t> seen(length / 64 + size_t(length % 64 != 0));
        for (auto index : indices) {
            const auto bit = uint64_t(1) << (index % 64);
            auto& word = seen[index / 64];
            if (word & bit)
                throw std::invalid_argument("repeated destination in update");
            word |= bit;
        }
    } else {
        std::unordered_set<size_t> seen;
        seen.reserve(indices.size());
        for (auto index : indices)
            if (!seen.insert(index).second)
                throw std::invalid_argument("repeated destination in update");
    }
}

V destination(const V& data, V* slot) {
    if (!data.form && !columnar(data)) {
        if (slot == &data && slot->writable())
            return std::move(*slot);
        // Vector copies retain the prototype for boxes and record rows.
        return {data.kind, data.shape, false, std::make_shared<Storage>(*data.payload)};
    }
    auto copy = allocate(element_form(data), data.shape);
    for (size_t j = 0, n = data.size(); j < n; ++j)
        assign(copy, j, data, j);
    return copy;
}

// A positional leading slice or one leading cell is contiguous. A direct
// store needs neither a list of positions nor a second copy of the focus.
V contiguous(const V& data, const V& key, const V& value, V* slot) {
    const auto length = data.shape.front().length;
    Shape shape;
    size_t lo;
    if (index_kind(key.kind)) {
        lo = normalize_index(ordinal(key), length);
        shape.assign(data.shape.begin() + 1, data.shape.end());
    } else {
        const auto& limits = key.get<Cells>();
        lo = normalize_index(ordinal(limits[0]), length, true);
        const auto hi = normalize_index(ordinal(limits[1]), length, true);
        if (lo > hi)
            throw std::invalid_argument("slice bounds out of order");
        shape = data.shape;
        shape.front() = {shape.front().name, hi - lo, {}};
    }
    if (value.kind != data.kind || value.shape != shape)
        mismatch();
    if (!value.size())
        return data;
    const auto base = lo * (data.size() / length);
    auto out = destination(data, slot);
    std::visit(
        [&](const auto& source) {
            using Buffer = std::decay_t<decltype(source)>;
            if constexpr (requires { source.data(); }) {
                auto& target = out.write<Buffer>();
                std::copy_n(source.data(), source.size(), target.data() + base);
            } else
                throw std::logic_error("unexpected replacement storage");
        },
        value.payload->contents());
    return out;
}

V update_index(const Cells& path, size_t next, const V& key, std::string_view name, const V& data,
               const V& replacement, V* slot);

V update(const Cells& path, size_t i, const V& data, const V& replacement, V* slot) {
    if (i == path.size())
        return replacement;
    const auto& step = path[i];
    const auto name = string(field(step, "name"));
    if (!has(step, "index")) {
        // An intermediate record may be private even when its field is
        // shared. Check ownership anew at each level of the path.
        if (slot == &data && data.kind == Kind::record && data.scalar() && slot->writable()) {
            auto& fields = slot->write<Fields>();
            auto it = fields.find(name);
            if (it == fields.end())
                throw std::invalid_argument("missing field " + name);
            auto& focus = it->second;
            auto next = update(path, i + 1, focus, replacement, &focus);
            focus = std::move(next);
            return std::move(*slot);
        }
        auto focus = field(data, name);
        auto changed = update(path, i + 1, focus, replacement, &focus);
        if (!data.scalar())
            throw std::invalid_argument("replace an individual record field");
        auto rec = data.get<Fields>();
        rec[name] = std::move(changed);
        return record(std::move(rec));
    }
    return update_index(path, i + 1, field(step, "index"), name, data, replacement, slot);
}

V update_index(const Cells& path, size_t next, const V& key, std::string_view name, const V& data,
               const V& replacement, V* slot) {
    const bool dense = data.kind >= Kind::integer && data.kind <= Kind::character && !data.form &&
                       !key.form && !replacement.form && next == path.size();
    if (dense && (key.kind == Kind::range || (index_kind(key.kind) && key.scalar())) &&
        axis_index(data.shape, name) == 0)
        return contiguous(data, key, replacement, slot);

    const auto p = positions(data, key, name);
    V changed;
    if (dense) {
        if (replacement.kind != data.kind || replacement.shape != p.shape)
            mismatch();
        changed = replacement;
    } else {
        auto focus = select_cells(data, p.shape, p.positions);
        auto original = describe_value(focus);
        changed = update(path, next, focus, replacement, &focus);
        if (!identical(original, describe_value(changed)))
            mismatch();
    }
    if (changed.form && !p.positions.empty())
        throw std::invalid_argument("a form cannot supply an element");
    distinct(p.positions, data.size());
    auto out = destination(data, slot);
    for (size_t j = 0; j < p.positions.size(); ++j)
        assign(out, p.positions[j], changed, j);
    return out;
}
} // namespace

HAP_ENTRY P hp_update(P path, P root, P value, Site site) {
    return result(site, [&] { return update(path->get<Cells>(), 0, *root, *value, nullptr); });
}
HAP_ENTRY P hp_consume_update(P path, V* root, P value, Site site) {
    return result(
        site, [&] { return update(path->get<Cells>(), 0, *root, *value, root == value ? nullptr : root); });
}
HAP_ENTRY P hp_tail_update(P path, P root, P value, Site site) {
    return result(site, [&] {
        auto slot = root == value ? nullptr : restart_argument(root);
        return update(path->get<Cells>(), 0, *root, *value, slot);
    });
}
HAP_ENTRY P hp_update_at(P key, P root, P value, Site site) {
    return result(site, [&] { return update_index({}, 0, *key, "", *root, *value, nullptr); });
}
HAP_ENTRY P hp_consume_update_at(P key, V* root, P value, Site site) {
    return result(site, [&] {
        auto slot = root == value || root == key ? nullptr : root;
        return update_index({}, 0, *key, "", *root, *value, slot);
    });
}
HAP_ENTRY P hp_tail_update_at(P key, P root, P value, Site site) {
    return result(site, [&] {
        auto slot = root == value || root == key ? nullptr : restart_argument(root);
        return update_index({}, 0, *key, "", *root, *value, slot);
    });
}
} // namespace hap::rt
