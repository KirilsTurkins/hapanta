#include "values/publication.hpp"
#include "array/array.hpp"

namespace hap::rt::transient {
// Materialize only the selected return value. Limit both nesting and
// total visits. A row can refer to the same subrow through many fields.
std::optional<V> publish(Word x, unsigned depth, unsigned& visits) {
    if (!x || !visits || depth > RecoveryCost::levels)
        return {};
    --visits;
    if (auto v = handle(x))
        return *v;
    if ((x & mask) == number_tag)
        return integer(number_value(x));
    if ((x & (mask | wide_bit)) == (index_tag | wide_bit))
        return stored(Kind::u64, std::vector<uint64_t>{static_cast<uint64_t>(index_number(x))});
    if ((x & mask) == index_tag)
        return stored(Kind::u32, std::vector<uint32_t>{static_cast<uint32_t>(x >> 3)});
    if ((x & mask) == fixed_tag)
        return stored(Kind::i64, std::vector<int64_t>{number_value(x)});
    if ((x & mask) == byte_tag)
        return stored(Kind::u8, Bytes{static_cast<uint8_t>(x >> 3)});
    if (x == no || x == yes)
        return flag(x == yes);
    if (x == nothing)
        return unit();
    if (primitive_form(x))
        return form(static_cast<Kind>((x - form_tag) >> 3));
    const auto* node = node_of(x);
    if (!node)
        return {};
    if (node->layout == Layout::text)
        return text(std::string(contents(*node)));
    if (node->layout == Layout::bytes)
        return byte_vector(contents(*node));
    if (node->layout == Layout::vector_form) {
        const auto base = vector_element(*node);
        if (primitive_form(base))
            return form(static_cast<Kind>((base - form_tag) >> 3), vector_shape(unknown));
        return {};
    }
    if (node->layout == Layout::boxes) {
        const auto& list = boxes(*node);
        V proto;
        if (list.witness) {
            auto sample = publish(list.witness, depth + 1, visits);
            if (!sample)
                return {};
            proto = element_form(*sample);
        } else {
            proto = box(form(Kind::u8, vector_shape(unknown)));
        }
        Cells cells;
        cells.reserve(node->size);
        for (size_t i = 0; i < node->size; ++i) {
            auto cell = publish(list.items[i], depth + 1, visits);
            if (!cell)
                return {};
            cells.push_back(std::move(*cell));
        }
        return stored(Kind::box, std::move(cells), vector_shape(node->size), std::move(proto));
    }
    if (node->layout == Layout::rows) {
        auto rows = static_cast<const Word*>(node->data);
        if (!node->size) {
            auto sample = publish(rows[0], depth + 1, visits);
            if (!sample)
                return {};
            return allocate(element_form(*sample), vector_shape(0));
        }
        Cells cells;
        cells.reserve(node->size);
        for (size_t i = 0; i < node->size; ++i) {
            auto cell = publish(rows[i], depth + 1, visits);
            if (!cell)
                return {};
            cells.push_back(std::move(*cell));
        }
        return assemble(cells, vector_shape(node->size));
    }
    if (node->layout == Layout::indices) {
        auto positions = static_cast<const uint32_t*>(node->data);
        return stored(Kind::u32, std::vector<uint32_t>(positions, positions + node->size),
                      vector_shape(node->size));
    }
    if (node->layout == Layout::integers) {
        auto first = static_cast<const Word*>(node->data);
        Numbers values;
        values.reserve(node->size);
        for (size_t i = 0; i < node->size; ++i)
            values.emplace_back(number_value(first[i]));
        return stored(Kind::integer, std::move(values), vector_shape(node->size));
    }
    if (node->layout == Layout::positions) {
        auto positions = static_cast<const uint32_t*>(node->data);
        Numbers values;
        values.reserve(node->size);
        for (size_t i = 0; i < node->size; ++i)
            values.emplace_back(Integer::natural(positions[i]));
        return stored(Kind::integer, std::move(values), vector_shape(node->size));
    }
    if (node->layout == Layout::flags) {
        const auto first = static_cast<const uint8_t*>(node->data);
        return stored(Kind::flag, Flags(first, first + node->size), vector_shape(node->size));
    }
    if (node->layout == Layout::strings) {
        auto words = static_cast<const TextItem*>(node->data);
        return stored(Kind::text, Strings(words, words + node->size), vector_shape(node->size));
    }
    if (node->layout == Layout::box) {
        if (auto item = publish(*static_cast<const Word*>(node->data), depth + 1, visits))
            return box(std::move(*item));
        return {};
    }
    if (node->layout != Layout::fields)
        return {};
    Fields fields;
    auto first = static_cast<const Field*>(node->data);
    for (size_t i = 0; i < node->size; ++i) {
        auto value = publish(first[i].value, depth + 1, visits);
        if (!value)
            return {};
        fields.emplace_hint(fields.end(), first[i].key(), std::move(*value));
    }
    return complete_record(record(std::move(fields)));
}

bool Arguments::prepare(Word l, Word r) {
    unsigned visits = RecoveryCost::limit;
    a = handle(l);
    b = handle(r);
    if (l && !a) {
        left = publish(l, 0, visits);
        if (!left)
            return false;
        a = &*left;
    }
    if (!b) {
        right = publish(r, 0, visits);
        if (!right)
            return false;
        b = &*right;
    }
    return true;
}

namespace {
// Links address scratch in words. The largest possible link can
// never set the bit reserved for an already checked composite.
static_assert(Space::capacity / sizeof(Word) < RecoveryCost::marker);

class Preflight {
    Space& space;
    unsigned& remaining;

    RecoveryCost composite(Word x, const Node& node, unsigned depth) {
        auto cost = RecoveryCost::read(node.auxiliary);
        if (cost.visits) {
            if (!cost.fits(remaining, depth))
                return {};
            remaining -= cost.visits;
            return cost;
        }

        --remaining;
        cost = RecoveryCost::leaf();
        auto child = [&](Word item) { return cost.include(visit(item, depth + 1)); };
        if (node.layout == Layout::fields) {
            auto fields = static_cast<const Field*>(node.data);
            for (size_t i = 0; i < node.size; ++i)
                if (!child(fields[i].value))
                    return {};
        } else {
            auto items = static_cast<const Word*>(node.data);
            size_t count = node.size;
            if (node.layout == Layout::boxes) {
                const auto& list = boxes(node);
                if (list.witness && !child(list.witness))
                    return {};
                items = list.items;
            } else {
                // A box has one item. An empty row array retains a
                // witness even though there are no result cells.
                count = node.layout == Layout::box ? 1 : std::max<size_t>(1, count);
            }
            for (size_t i = 0; i < count; ++i)
                if (!child(items[i]))
                    return {};
        }

        // Descriptor storage can be read-only outside this thread's
        // live region. Preserve the link on extendible records. Reuse
        // of a released descriptor always initializes the whole header.
        if (!node.auxiliary && space.in_suffix(x, 0))
            reinterpret_cast<Node*>(x - object_tag)->auxiliary = cost.packed();
        return cost;
    }

  public:
    Preflight(Space& space, unsigned& visits) : space(space), remaining(visits) {}
    RecoveryCost visit(Word x, unsigned depth) {
        if (!x || x == wildcard || depth > RecoveryCost::levels || !remaining)
            return {};
        if (auto node = node_of(x)) {
            switch (node->layout) {
            case Layout::text:
            case Layout::bytes:
            case Layout::indices:
            case Layout::integers:
            case Layout::positions:
            case Layout::flags:
            case Layout::strings:
                break;
            case Layout::vector_form:
                if (!primitive_form(vector_element(*node)))
                    return {};
                break;
            case Layout::box:
            case Layout::boxes:
            case Layout::fields:
            case Layout::rows:
                return composite(x, *node, depth);
            default:
                return {};
            }
        }
        --remaining;
        return RecoveryCost::leaf();
    }
};
} // namespace

// Verify saved values without allocating their durable representations.
bool recoverable(Space& space, Word x, unsigned& visits) {
    return Preflight(space, visits).visit(x, 0).visits != 0;
}

V materialize(Word value) {
    unsigned visits = RecoveryCost::limit;
    if (auto result = publish(value, 0, visits))
        return std::move(*result);
    throw std::logic_error("unrecoverable request result");
}

} // namespace hap::rt::transient
