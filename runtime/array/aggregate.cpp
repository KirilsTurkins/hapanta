#include "array/classify.hpp"

#include <type_traits>

namespace hap::rt {
namespace {
template <class T> bool combine(Math op, T& acc, const T& v) {
    if constexpr (std::is_same_v<T, uint8_t>) {
        acc = op == Math::land ? acc && v : op == Math::lor ? acc || v : acc != v;
    } else if (op == Math::add) {
        if constexpr (std::is_same_v<T, int32_t>) {
            const int64_t total = int64_t(acc) + v;
            if (total < INT32_MIN || total > INT32_MAX)
                return false;
            acc = static_cast<int32_t>(total);
        } else
            acc = acc + v;
    } else if constexpr (std::is_floating_point_v<T>)
        acc = extreme(op, acc, v);
    else if (op == Math::min ? v < acc : v > acc)
        acc = v;
    return true;
}

template <class T>
V accumulate(Math op, const V& f, const V& keys, const Groups* plan, const V& data, Site site) {
    std::vector<T> buffer;
    if (plan)
        buffer.reserve(plan->first.size());
    const auto& values = data.get<std::vector<T>>();
    auto consume = [&](size_t i, size_t group) {
        if (group == buffer.size()) {
            buffer.push_back(values[i]); // the first item seeds the group, including negative zero
            return true;
        }
        return combine(op, buffer[group], values[i]);
    };
    bool ok = true;
    if (plan) {
        for (size_t i = 0; i < plan->id.size(); ++i)
            if (!consume(i, plan->id[i])) {
                ok = false;
                break;
            }
    } else
        ok = classify(keys, consume);
    // A group overflowing late in the input can come first in the
    // result. Recover the exact group, element and site in group order.
    if (!ok)
        return grouped(f, keys, data, site);
    const auto count = buffer.size();
    return stored(data.kind, std::move(buffer), vector_shape(count));
}
} // namespace

V aggregate(Math op, const V& f, const V& keys, const Groups* plan, const V& data, Site site) {
    vector_keys(keys);
    if (data.shape != keys.shape)
        throw std::invalid_argument("key and value axes differ");
    if (!keys.form && !data.form && data.size()) {
        if (op == Math::land || op == Math::lor || op == Math::lxor) {
            if (data.kind == Kind::flag)
                return accumulate<uint8_t>(op, f, keys, plan, data, site);
        } else {
            if (data.kind == Kind::i32)
                return accumulate<int32_t>(op, f, keys, plan, data, site);
            if (data.kind == Kind::f32)
                return accumulate<float>(op, f, keys, plan, data, site);
            if (data.kind == Kind::f64)
                return accumulate<double>(op, f, keys, plan, data, site);
            if (exact(data.kind))
                return accumulate<Exact>(op, f, keys, plan, data, site);
        }
    }
    return grouped(f, keys, data, site);
}
V group_sum(const V& f, const Groups& g, const V& data, Site site) {
    return aggregate(Math::add, f, g.keys, &g, data, site);
}

#define GROUP(name, op)                                                                                      \
    HAP_ENTRY P hp_group_##name(P keys, P data, P f, Site s) {                                              \
        return result(s, [&] { return aggregate(Math::op, *f, *keys, nullptr, *data, s); });                 \
    }                                                                                                        \
    HAP_ENTRY P hp_##name##_plan(P plan, P data, P f, Site s) {                                             \
        return result(s, [&] {                                                                               \
            const auto& g = *std::static_pointer_cast<Groups>(plan->get<Resource>());                        \
            return aggregate(Math::op, *f, g.keys, &g, *data, s);                                            \
        });                                                                                                  \
    }
GROUP(sum, add)
GROUP(min, min)
GROUP(max, max)
GROUP(and, land)
GROUP(or, lor)
GROUP(xor, lxor)
#undef GROUP
} // namespace hap::rt
