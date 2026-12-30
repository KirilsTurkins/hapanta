#include "array/array.hpp"
#include "array/index.hpp"
#include "core/filter.hpp"
#include "core/columns.hpp"
#include "core/slice.hpp"

#include <algorithm>
#include <numeric>

namespace hap::rt {

V range(size_t start, size_t stop) {
    return stored(Kind::range, Cells{natural(start), natural(stop)});
}

void mask_axis(const Shape& key, const Axis& dim) {
    if ((named(key) && key[0].name != dim.name) ||
        (key[0].length != unknown && dim.length != unknown && key[0].length != dim.length))
        throw std::invalid_argument("mask does not match the selected axis");
}

namespace {
Positions axis_positions(const V& array, const V& key, size_t pos, P amount = nullptr) {
    const auto& dim = array.shape[pos];
    auto axes = array.shape;
    std::vector<size_t> indices;
    bool scalar = key.scalar() && index_kind(key.kind);
    size_t length = unknown;
    if (key.kind == Kind::range) {
        const auto& limits = key.get<Cells>();
        if (dim.length != unknown && !limits[0].form && !limits[1].form) {
            auto lo = normalize_index(ordinal(limits[0]), dim.length, true);
            auto hi = normalize_index(ordinal(limits[1]), dim.length, true);
            if (lo > hi)
                throw std::invalid_argument("slice bounds out of order");
            length = hi - lo;
            if (!array.form) {
                indices.resize(length);
                std::iota(indices.begin(), indices.end(), lo);
            }
        }
    } else if (index_kind(key.kind) && key.shape.size() <= 1) {
        length = key.size();
        if (!key.form && dim.length != unknown) {
            const auto [keep, last] = selection::take_limit(scalar ? nullptr : amount, length);
            const auto first = last ? length - keep : 0;
            indices.reserve(keep);
            // Normalize every position before shortening the shape.
            // A discarded row can still have the first invalid index.
            size_t j = 0;
            auto append = [&](int64_t raw) {
                const auto at = normalize_index(raw, dim.length);
                if (j >= first && j < first + keep)
                    indices.push_back(at);
                ++j;
            };
            if (fixed(key.kind)) {
                with_fixed(key.kind, [&]<class T> {
                    for (auto v : elements<T>(key))
                        append(ordinal_number(v));
                });
            } else {
                for (const auto& i : key.get<Numbers>())
                    append(i.n.signed64());
            }
            if (keep < length) {
                axes[pos].length = length;
                (void)volume(axes);
                length = keep;
            }
        }
    } else if (key.kind == Kind::flag && key.shape.size() == 1) {
        mask_axis(key.shape, dim);
        if (!key.form) {
            const auto& flags = key.get<Flags>();
            const auto [keep, last] = selection::take_limit(amount, flags.size());
            if (last) {
                for (size_t i = flags.size(); i && indices.size() < keep; --i)
                    if (flags[i - 1])
                        indices.push_back(i - 1);
                std::reverse(indices.begin(), indices.end());
            } else {
                for (size_t i = 0; i < flags.size() && indices.size() < keep; ++i)
                    if (flags[i])
                        indices.push_back(i);
            }
            length = indices.size();
        }
    } else
        throw std::invalid_argument("expected an index, slice, gather or flag mask");
    if (scalar)
        axes.erase(axes.begin() + static_cast<ptrdiff_t>(pos));
    else
        axes[pos] = {dim.name, length, {}};
    return {std::move(axes), std::move(indices)};
}
} // namespace

// Scattered updates need the full list of destination cells. Reads
// consume the axis indices directly and can copy contiguous blocks.
Positions positions(const V& array, const V& key, std::string_view axis) {
    const auto pos = axis_index(array.shape, axis);
    auto selected = axis_positions(array, key, pos);
    const auto count = array.form || key.form ? 0 : volume(selected.shape);
    if (!count)
        return {std::move(selected.shape), {}};
    if (array.shape.size() == 1)
        return selected;
    const auto width = array.shape[pos].length;
    const auto after = strides(array.shape)[pos];
    const auto before = array.size() / (after * width);
    Positions out{std::move(selected.shape), {}};
    out.positions.reserve(count);
    for (size_t chunk = 0; chunk < before; ++chunk) {
        for (auto i : selected.positions) {
            const auto base = (chunk * width + i) * after;
            for (size_t j = 0; j < after; ++j)
                out.positions.push_back(base + j);
        }
    }
    return out;
}
namespace {
V read_rows(const V& x, const V& key, std::string_view axis, P amount, bool borrow = false) {
    const auto i = axis_index(x.shape, axis);
    if (borrow && (i || key.kind != Kind::range) && borrowed(x))
        return read_rows(materialize(x), key, axis, amount);
    // Take always applies to the leading dimension. An unrecognized or
    // invalid amount is only a hint. The original take still validates it.
    if (i || x.form || key.form)
        amount = nullptr;
    if (x.shape.size() == 1 && index_kind(key.kind) && key.scalar() && !key.form && !x.form)
        return slice_item(x, normalize_index(ordinal(key), x.size()));
    if (key.kind == Kind::range && !key.form) {
        const auto length = x.shape[i].length;
        if (length != unknown) {
            const auto& limits = key.get<Cells>();
            const auto lo = normalize_index(ordinal(limits[0]), length, true);
            const auto hi = normalize_index(ordinal(limits[1]), length, true);
            if (lo > hi)
                throw std::invalid_argument("slice bounds out of order");
            if (borrow && !i && !x.form && slice_type(x.kind))
                return borrow_slice(x, lo, hi);
            const auto [keep, last] = selection::take_limit(amount, hi - lo);
            return last ? slice(x, i, hi - keep, hi) : slice(x, i, lo, lo + keep);
        }
    }
    auto p = axis_positions(x, key, i, amount);
    if (key.form || x.form) {
        auto t = element_form(x);
        t.shape = std::move(p.shape);
        return t;
    }
    return gather_axis(x, std::move(p.shape), i, p.positions);
}

// The difference pass has proved that the integer indices are affine.
// The valid raw interval is [-width,width). It is contiguous even though
// negative positions wrap. Locate the first failure without traversing
// a rejected range and use the ordinary conversion and index diagnostics.
P affine(P data, P samples, Site axis, Site site, P length, P amount) {
    return result(site, [&] {
        const auto pos = axis_index(data->shape, axis);
        const auto width = data->shape[pos].length;
        if (samples->kind != Kind::integer)
            throw std::invalid_argument("expected an index, slice, gather or flag mask");
        const auto n = length->form ? unknown : count(*length);
        auto shape = data->shape;
        shape[pos] = {shape[pos].name, n, {}};
        if (samples->form || length->form || width == unknown) {
            auto out = element_form(*data);
            out.shape = std::move(shape);
            return out;
        }
        if (!n)
            return slice(*data, pos, 0, 0);
        const auto& values = samples->get<Numbers>();
        const auto origin = values.at(0).n.signed64();
        auto first = normalize_index(origin, width);
        if (n == 1)
            return slice(*data, pos, first, first + 1);
        const auto second = values.at(1).n.signed64();
        const bool backwards = second < origin;
        auto start = size_t(origin);
        const auto step = size_t(second) - start;
        if (step) {
            const size_t magnitude = backwards ? size_t{0} - step : step;
            const size_t room = backwards ? start + width : width - 1 - start;
            const size_t valid_steps = room / magnitude;
            if (n - 1 > valid_steps) {
                const auto bad =
                    values[0].n + Integer::natural(valid_steps + 1) * (values[1].n - values[0].n);
                (void)normalize_index(bad.signed64(), width);
                throw std::logic_error("invalid progression bounds");
            }
        }
        // Only now is the full progression known to be valid. A suffix
        // advances the raw origin before negative positions wrap.
        const auto [keep, last] = selection::take_limit(data->form ? nullptr : amount, n);
        if (keep < n) {
            (void)volume(shape);
            shape[pos].length = keep;
            if (!keep)
                return slice(*data, pos, 0, 0);
            if (last) {
                start += (n - keep) * step;
                first = start < width ? start : start + width;
            }
        }
        // A unit stride that stays on one side of zero is a slice.
        if (step == 1 || step == size_t{0} - 1) {
            const auto lo = backwards ? width - 1 - first : first;
            if (keep <= width - lo)
                return slice(*data, pos, lo, lo + keep, backwards);
        }
        if (data->form) {
            auto out = element_form(*data);
            out.shape = std::move(shape);
            return out;
        }
        return gather_progression(*data, std::move(shape), pos, start, step);
    });
}

} // namespace
V select(const V& x, const V& key, std::string_view axis) {
    return read_rows(x, key, axis, nullptr);
}
HAP_ENTRY P hp_take_rows(P data, P key, Site axis, Site site, P amount) {
    return result(site, [&] { return read_rows(*data, *key, axis, amount); });
}
HAP_ENTRY P hp_sample_gather(P data, P samples, Site axis, Site site, P length) {
    return affine(data, samples, axis, site, length, nullptr);
}
HAP_ENTRY P hp_sample_take_rows(P data, P samples, P amount, Site site, P length) {
    return affine(data, samples, "", site, length, amount);
}

V apply_view(const V& path, const V& root) {
    auto data = root;
    for (const auto& step : path.get<Cells>()) {
        auto name = string(field(step, "name"));
        data = has(step, "index") ? select(data, field(step, "index"), name) : field(data, name);
    }
    return data;
}
HAP_ENTRY P hp_range(P lo, P hi, P, Site s) {
    return result(s, [&] {
        if (!index_kind(lo->kind) || !index_kind(hi->kind) || !lo->scalar() || !hi->scalar())
            throw std::invalid_argument("expected an integer at each slice bound");
        auto key = stored(Kind::range, Cells{*lo, *hi});
        key.form = lo->form || hi->form;
        return key;
    });
}
HAP_ENTRY P hp_select(P data, P key, const char* name, Site s) {
    return result(s, [&] { return select(*data, *key, name); });
}
HAP_ENTRY P hp_select_field(P data, P key, Site name, Site sites) {
    const auto projection = sites + std::string_view(sites).size() + 1;
    if (columnar(*data) && data->get<Columns>().values.contains(name)) {
        return result(sites, [&] { return select(read_column(*data, name), *key, ""); });
    }
    auto row = at(sites, [&] { return select(*data, *key, ""); });
    return result(projection, [&] { return field(row, name); });
}
HAP_ENTRY P hp_borrow_select(P data, P key, const char* name, Site s) {
    return result(s, [&] { return read_rows(*data, *key, name, nullptr, true); });
}
HAP_ENTRY P hp_view(P, P, P, Site) {
    return keep(stored(Kind::view, Cells{}));
}
HAP_ENTRY P hp_focus(P path, P selector, const char* name, Site s) {
    return result(s, [&] {
        Fields f{{"name", text(name)}};
        if (selector)
            f["index"] = *selector;
        auto next = path->get<Cells>();
        next.push_back(record(std::move(f)));
        return stored(Kind::view, std::move(next));
    });
}
HAP_ENTRY P hp_read_view(P path, P root, P, Site s) {
    return result(s, [&] { return apply_view(*path, *root); });
}

} // namespace hap::rt
