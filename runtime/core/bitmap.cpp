#include "core/matches.hpp"

namespace hap::rt {
namespace {
using namespace selection;

struct Bitmap final : Opaque {
    Shape axes;
    bool symbolic;
    std::vector<uint64_t> words;

    Bitmap(Shape shape, bool is_form) : axes(std::move(shape)), symbolic(is_form) {
        if (!symbolic)
            words.resize(size() / 64 + size_t(size() % 64 != 0));
    }
    size_t size() const {
        return axes[0].length;
    }
    size_t mask(size_t i, size_t) const {
        return words[i / 64];
    }
    size_t count() const {
        size_t total = 0;
        for (auto bits : words)
            total += std::popcount(bits);
        return total;
    }
};
const Bitmap& bits(P value) {
    return static_cast<const Bitmap&>(*value->get<Resource>());
}

template <class T, Kind K> P build(P limit, P keys, Filter<T> code, Site site) {
    return result(site, [&] {
        if (keys->kind != K || keys->shape.size() != 1 || limit->kind != K || !limit->scalar())
            throw std::logic_error("inconsistent bitmap keys");
        auto out = std::make_shared<Bitmap>(keys->shape, keys->form || limit->form);
        if (!out->symbolic) {
            const auto* threshold = limit->get<std::vector<T>>().data();
            const auto* data = keys->get<std::vector<T>>().data();
            const auto size = out->size();
            auto* words = out->words.data();
            auto fill = [=](size_t base, size_t count) noexcept -> uint64_t {
                for (size_t j = base; j < base + count; ++j) {
                    const auto i = j * 64;
                    words[j] = code(threshold, data + i, nullptr, std::min<size_t>(64, size - i));
                }
                return 0;
            };
            constexpr size_t grain = (1u << 20) / (64 * sizeof(T));
            if (out->words.size() < 4 * grain)
                fill(0, out->words.size());
            else
                work::split(out->words.size(), grain, 8, fill);
        }
        return stored(Kind::opaque, Resource(std::move(out)));
    });
}

template <Math op> P combine(P a, P b, Site site) {
    return result(site, [&] {
        const auto& y = bits(b);
        const auto& x = a ? bits(a) : y;
        auto out = std::make_shared<Bitmap>(a ? agree(x.axes, y.axes) : y.axes, x.symbolic || y.symbolic);
        for (size_t i = 0; i < out->words.size(); ++i) {
            const auto l = x.words[i], r = y.words[i];
            out->words[i] = op == Math::land   ? l & r
                            : op == Math::lor  ? l | r
                            : op == Math::lxor ? l ^ r
                                               : ~r;
        }
        // Every operation keeps the unused high bits of the final
        // word clear. This also makes short all-true tests unambiguous.
        if constexpr (op == Math::lnot) {
            const auto n = out->size() % 64;
            if (!out->symbolic && n)
                out->words.back() &= (uint64_t{1} << n) - 1;
        }
        return stored(Kind::opaque, Resource(std::move(out)));
    });
}

template <Math op> P test(P input, const char* axis, Site site) {
    return result(site, [&] {
        const auto& set = bits(input);
        (void)axis_index(set.axes, axis);
        if (set.symbolic)
            return form(Kind::flag);
        if (!set.size())
            return identity(op, Kind::flag);
        if constexpr (op == Math::lxor)
            return flag(set.count() % 2 != 0);
        else if constexpr (op == Math::lor)
            return flag(std::any_of(set.words.begin(), set.words.end(), [](auto n) { return n != 0; }));
        else
            return flag(set.count() == set.size());
    });
}

enum class Use { values, sum, count };
template <Use use> P pick(P data, P mask, Site site, Site fold = nullptr) {
    return result(site, [&]() -> V {
        const auto& set = bits(mask);
        if (data->shape.size() != 1)
            throw std::logic_error("inconsistent bitmap column");
        mask_axis(set.axes, data->shape[0]);
        if constexpr (use == Use::count)
            return set.symbolic ? form(Kind::integer) : natural(set.count());
        else {
            constexpr bool sum = use == Use::sum;
            if (data->form || set.symbolic) {
                if constexpr (sum)
                    return form(data->kind);
                else
                    return form(data->kind,
                                Shape{{data->shape[0].name, set.symbolic ? unknown : set.count(), {}}});
            }
            switch (data->kind) {
            case Kind::i32:
                return gather<int32_t, sum>(set, *data, fold);
            case Kind::f32:
                return gather<float, sum>(set, *data, fold);
            case Kind::f64:
                return gather<double, sum>(set, *data, fold);
            default:
                throw std::logic_error("unsupported bitmap column");
            }
        }
    });
}
} // namespace

#define BITMAP(T, K)                                                                                         \
    HAP_ENTRY P hp_bitmap_build_##K(P limit, P keys, Filter<T> code, Site site) {                           \
        return build<T, Kind::K>(limit, keys, code, site);                                                   \
    }
BITMAP(int32_t, i32)
BITMAP(float, f32)
BITMAP(double, f64)
#undef BITMAP
HAP_ENTRY P hp_bitmap_and(P a, P b, P, Site s) {
    return combine<Math::land>(a, b, s);
}
HAP_ENTRY P hp_bitmap_or(P a, P b, P, Site s) {
    return combine<Math::lor>(a, b, s);
}
HAP_ENTRY P hp_bitmap_xor(P a, P b, P, Site s) {
    return combine<Math::lxor>(a, b, s);
}
HAP_ENTRY P hp_bitmap_not(P, P b, P, Site s) {
    return combine<Math::lnot>(nullptr, b, s);
}
HAP_ENTRY P hp_bitmap_all(P, P b, const char* axis, Site s) {
    return test<Math::land>(b, axis, s);
}
HAP_ENTRY P hp_bitmap_any(P, P b, const char* axis, Site s) {
    return test<Math::lor>(b, axis, s);
}
HAP_ENTRY P hp_bitmap_odd(P, P b, const char* axis, Site s) {
    return test<Math::lxor>(b, axis, s);
}
HAP_ENTRY P hp_bitmap_count(P, P b, P, Site s) {
    return result(s, [&] {
        const auto& set = bits(b);
        return set.symbolic ? form(Kind::integer) : natural(set.count());
    });
}
HAP_ENTRY P hp_bitmap_indices(P, P b, P, Site s) {
    return result(s, [&] {
        const auto& set = bits(b);
        return set.symbolic ? form(Kind::integer, vector_shape(unknown)) : indices(set, nullptr);
    });
}
HAP_ENTRY P hp_bitmap_filter(P data, P mask, P, Site s) {
    return pick<Use::values>(data, mask, s);
}
HAP_ENTRY P hp_bitmap_tally(P data, P mask, P, Site s) {
    return pick<Use::count>(data, mask, s);
}
HAP_ENTRY P hp_bitmap_sum(P data, P mask, Site selector, Site fold) {
    return pick<Use::sum>(data, mask, selector, fold);
}
} // namespace hap::rt
