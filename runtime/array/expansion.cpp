#include "array/array.hpp"
#include "array/boundary.hpp"
#include "array/binary.hpp"
#include "common/sparse_layout.hpp"
#include "core/fixed.hpp"
#include "core/packing.hpp"
#include "core/text_output.hpp"
#include "common/byte_shape.hpp"
#include "core/slice.hpp"

#include <cstring>

namespace hap::rt {
HAP_ENTRY P hp_join_fold(P, P, P, Site, const char*);
HAP_ENTRY P hp_join_tree(P, P, P, Site, const char*);

namespace {
Site next(Site s) {
    return s + std::strlen(s) + 1;
}

// Word stores overlap only private scratch. The final store can extend
// a full eight bytes past the logical result for a zero-length last
// piece. Both the measuring pass and the emitting pass have bounded input.
template <class Buffer> V emit_pieces(const V& data, ByteKernel kernel, unsigned width, Site tags) {
    auto input = elements<uint8_t>(data);
    Buffer out;
    constexpr size_t padding = sizeof(uint64_t);
    if (width && input.size() > (out.max_size() - padding) / width)
        return {};
    auto bytes = input.size() * width;
    if (bytes > 4096)
        bytes = kernel(input.data(), nullptr, input.size());
    auto fill = [&](uint8_t* dst) {
        auto n = kernel(input.data(), dst, input.size());
        if (n > bytes)
            throw std::logic_error("inconsistent byte expansion");
        return n;
    };
    if constexpr (std::is_same_v<Buffer, Bytes>) {
        out.resize(bytes + padding);
        auto n = fill(out.data());
        out.resize(n);
        return box(stored(Kind::u8, std::move(out), vector_shape(n)));
    } else {
        auto word = generate_text(bytes + padding, fill);
        if (tags)
            return tag(tags, std::move(word));
        return word;
    }
}

enum class Output { boxed, checked, text };
template <bool Tree, Output mode>
P expand(P fn, P data, P params, Site labels, ByteKernel kernel, uint64_t descriptor) {
    const auto sites = mode == Output::checked ? next(next(labels)) : labels;
    return result(sites, [&] {
        const auto shape = ByteShape::read(descriptor);
        if (!data->form && data->kind == Kind::u8 && data->shape.size() == 1 && data->size()) {
            using Buffer = std::conditional_t<mode == Output::boxed, Bytes, std::string>;
            auto out =
                emit_pieces<Buffer>(*data, kernel, shape.output, mode == Output::checked ? labels : nullptr);
            if (out.payload)
                return out;
        }
        // Empty frames, forms, higher ranks and dynamic mismatches must
        // still run the original mapper and reduction at their own sites.
        Scope frame;
        auto input = materialize(*data);
        auto mapped = invoke(*fn, nullptr, &input, sites);
        const auto fold_site = next(sites);
        const auto joined =
            (Tree ? hp_join_tree : hp_join_fold)(nullptr, &mapped, params, fold_site, "boxed");
        if constexpr (mode != Output::boxed) {
            const auto open_site = next(fold_site);
            auto bytes = at(open_site, [&] { return open(*joined); });
            if constexpr (mode == Output::checked)
                return *hp_utf8(nullptr, &bytes, labels, next(open_site));
            else
                return at(next(open_site), [&] { return decode_text(form(Kind::text), bytes); });
        } else
            return *joined;
    });
}
} // namespace

#define EXPAND(name, tree, mode)                                                                             \
    HAP_ENTRY P hp_expand_##name(P f, P data, P params, Site sites, ByteKernel kernel,                      \
                                  uint64_t descriptor) {                                                     \
        return expand<tree, Output::mode>(f, data, params, sites, kernel, descriptor);                       \
    }
EXPAND(fold, false, boxed)
EXPAND(tree, true, boxed)
EXPAND(fold_text, false, checked)
EXPAND(tree_text, true, checked)
EXPAND(fold_decode, false, text)
EXPAND(tree_decode, true, text)
#undef EXPAND

namespace {
// Grow one flat vector. Bad indices, a missing upper sentinel, named
// output axes or other dynamic differences replay the source calls.
// An unused bad entry is unobservable and must not reject the table.
template <class T> V map_spans(const V& data, const V& keys, const V& edges, const V& values) {
    auto input = elements<T>(data), table = elements<T>(keys), pool = elements<T>(values);
    BoundarySearch<T> lookup(table, input.size());
    std::vector<T> out;
    out.reserve(input.size());
    const auto* limits = input_data(edges);
    const auto count = edges.size();
    auto edge = [&](size_t i) -> uint64_t {
        switch (edges.kind) {
        case Kind::u8:
            return static_cast<const uint8_t*>(limits)[i];
        case Kind::u16:
            return static_cast<const uint16_t*>(limits)[i];
        case Kind::u32:
            return static_cast<const uint32_t*>(limits)[i];
        default:
            return static_cast<const uint64_t*>(limits)[i];
        }
    };
    for (const auto probe : input) {
        auto i = lookup(probe);
        if (i == table.size())
            return {};
        if (table[i] != probe) {
            out.push_back(probe);
            continue;
        }
        if (i + 1 >= count)
            return {};
        const auto first = edge(i), last = edge(i + 1);
        if (first > last || last > pool.size() || last - first > out.max_size() - out.size())
            return {};
        if (last == first + 1)
            out.push_back(pool[first]);
        else if (last != first)
            out.insert(out.end(), pool.data() + first, pool.data() + last);
    }
    const auto n = out.size();
    return box(stored(data.kind, std::move(out), vector_shape(n)));
}

V expand_table(P fn, P data, Native body, SparseLayout layout) {
    if (fn->kind != Kind::verb || fn->form || !fn->scalar() || data->form || data->shape.size() != 1 ||
        !fixed(data->kind) || !data->size() || !layout.valid())
        return {};
    const auto& verb = *fn->get<Closure>();
    if (verb.operation || verb.prepare || verb.rules.size() != 1)
        return {};
    const auto& rule = verb.rules.front();
    if (rule.body != body || rule.effect || rule.dyad || !rule.rcell || rule.returns.form || rule.rform ||
        !rule.right.form || !rule.right.scalar() || rule.right.kind != data->kind ||
        rule.env.kind != Kind::any || !rule.env.payload)
        return {};
    const auto& captures = rule.env.get<Cells>();
    if (captures.size() != 3)
        return {};
    const auto& keys = captures[layout.keys - 1];
    const auto& edges = captures[layout.edges - 1];
    const auto& values = captures[layout.values - 1];
    if (keys.form || edges.form || values.form || keys.shape.size() != 1 || edges.shape.size() != 1 ||
        values.shape.size() != 1 || named(values.shape) || keys.kind != data->kind ||
        values.kind != data->kind || edges.kind < Kind::u8 || edges.kind > Kind::u64)
        return {};
    return with_fixed(data->kind, [&]<class T> { return map_spans<T>(*data, keys, edges, values); });
}

P sparse(P fn, P data, P params, Site sites, Native body, uint64_t descriptor, bool tree) {
    return result(sites, [&] {
        auto out = expand_table(fn, data, body, SparseLayout::read(descriptor));
        if (out.payload)
            return out;
        Scope frame;
        auto input = materialize(*data);
        auto mapped = invoke(*fn, nullptr, &input, sites);
        return *(tree ? hp_join_tree : hp_join_fold)(nullptr, &mapped, params, next(sites), "boxed");
    });
}
} // namespace
HAP_ENTRY P hp_sparse_tree(P f, P data, P params, Site sites, Native body, uint64_t layout) {
    return sparse(f, data, params, sites, body, layout, true);
}
HAP_ENTRY P hp_sparse_fold(P f, P data, P params, Site sites, Native body, uint64_t layout) {
    return sparse(f, data, params, sites, body, layout, false);
}
} // namespace hap::rt
