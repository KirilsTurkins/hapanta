#include "values/invocation.hpp"
#include "values/integers.hpp"
#include "array/joins.hpp"
#include "core/columns.hpp"
#include <cstring>

namespace hap::rt::transient {
// Only concrete, unlabeled, one-dimensional arrays are represented
// without axes. Rank extension and cell assembly remain in map_cells.
namespace {
bool vector(const V& v) {
    return !v.form && v.shape.size() == 1 && !named(v.shape) && v.shape[0].variable.empty();
}
bool byte_box(Word x) {
    auto item = object(x, Layout::box);
    std::string_view bytes;
    return item && byte_span(*static_cast<const Word*>(item->data), bytes);
}
Word flag_fold(Word seed, Word data, const char* label, bool all) {
    std::string_view flags;
    if (seed || (label && *label) || !flags_span(data, flags))
        return 0;
    return truth_word((flags.find(static_cast<char>(!all)) == flags.npos) == all);
}
} // namespace

HAP_ENTRY Word hp_local_fold_and(Word seed, Word data, const char* axis, Space*) {
    return flag_fold(seed, data, axis, true);
}
HAP_ENTRY Word hp_local_fold_or(Word seed, Word data, const char* axis, Space*) {
    return flag_fold(seed, data, axis, false);
}

HAP_ENTRY Word hp_local_fold_xor(Word seed, Word data, const char* axis, Space*) {
    std::string_view flags;
    if (seed || (axis && *axis) || !flags_span(data, flags) || flags.empty())
        return 0;
    return truth_word((std::count(flags.begin(), flags.end(), char{1}) & 1) != 0);
}

HAP_ENTRY Word hp_local_iota(Word, Word x, Word, Space* space) {
    int64_t n;
    if (!number(x, n) || n < 0 || n > 64)
        return 0;
    auto values = space->take<Word>(std::max<size_t>(1, static_cast<size_t>(n)));
    if (!values)
        return 0;
    for (int64_t i = 0; i < n; ++i)
        values[i] = number_word(i);
    return space->put(Layout::integers, values, static_cast<size_t>(n));
}

HAP_ENTRY Word hp_local_sort_integers(Word data, Word descending, Word, Space* space) {
    auto values = small_integers(data, *space);
    if (!values.data())
        return 0;
    if (values.size() < 2)
        return data;
    auto out = space->take<Word>(values.size());
    if (!out)
        return 0;
    std::copy(values.begin(), values.end(), out);
    // The grade and the gather have the same source. Ties are equal
    // integers, so their original positions are unobservable here.
    std::sort(out, out + values.size(), [descending](Word a, Word b) {
        return descending ? number_value(a) > number_value(b) : number_value(a) < number_value(b);
    });
    return space->put(Layout::integers, out, values.size());
}

namespace {
// Positional vectors and concrete primitive scalars have a single
// stride. The shared call and allocation budgets bound the map.
// Named axes and empty prototypes stay in the ordinary mapper.
struct EachInput {
    const Word* words = nullptr;
    const V* records = nullptr;
    std::span<const TextItem> strings;
    Word repeat = 0, element = 0;
    size_t size = 0;

    bool read(Word x, Space& space) {
        if (auto kind = primitive(x)) {
            element = kind;
            repeat = x;
            return true;
        }
        if (auto list = object(x, Layout::boxes)) {
            words = boxes(*list).items;
            size = list->size;
        } else if (auto rows = object(x, Layout::rows)) {
            words = static_cast<const Word*>(rows->data);
            size = rows->size;
        } else if (auto v = handle(x); v && v->kind == Kind::record && vector(*v) && v->payload) {
            auto values = v->payload->get_if<Cells>();
            if (!values || values->size() != v->size())
                return false;
            records = values->data();
            size = values->size();
        } else if (strings_span(x, space, strings)) {
            element = form_word(Kind::text);
            size = strings.size();
        } else {
            auto numbers = small_integers(x, space);
            element = form_word(Kind::integer);
            words = numbers.data();
            size = numbers.size();
        }
        return size != 0;
    }
    bool matches(Parameter check) const {
        using Test = Parameter::Test;
        return check.test == Test::any || (check.test == Test::scalar && element &&
                                           (check.kind == Kind::any || element == form_word(check.kind)));
    }
    Word item(size_t i) const {
        return repeat ? repeat : words ? words[i] : records ? borrow(records + i) : strings[i].ref();
    }
};

// A typed parameter can share selection only when the representation
// proves the same scalar kind for every item. The first item alone
// cannot establish the remaining cells' kinds.
LocalRule mapping(Word verb, bool dyad, const EachInput& a, const EachInput& b) {
    if (auto target = bound_method(verb)) {
        if (!target->effect && target->dyad == dyad && (!dyad || a.matches(target->left)) &&
            b.matches(target->right))
            return {target->body, target->env, dyad};
    } else if (auto node = object(verb, Layout::closure)) {
        const auto& rule = *static_cast<const LocalRule*>(node->data);
        if (rule.dyad == dyad)
            return rule;
    }
    return {};
}

// A nested map inherits the outermost cell position. Keep handles
// alive for the result even when a cell borrows a newly owned value.
struct Position {
    size_t& current = arena.current_index;
    size_t saved = current;
    ~Position() {
        current = saved;
    }
};

// The gathered frame is indexed by result ordinal. Position still
// records the result ordinal for faults and nested maps.
struct SelectedInput : EachInput {
    const uint32_t* positions = nullptr;
    Word item(size_t i) const {
        return EachInput::item(positions[i]);
    }
};

template <class Right, class Apply>
bool map_items(const EachInput& a, const Right& b, bool dyad, std::span<Word> results, Apply apply) {
    Position index;
    for (size_t i = 0; i < results.size(); ++i) {
        if (index.saved == unknown)
            index.current = i;
        auto x = dyad ? a.item(i) : 0;
        auto y = b.item(i);
        if ((dyad && !x) || !y || !(results[i] = apply(x, y)))
            return false;
    }
    return true;
}

template <class Right> Word each(const EachInput& a, const Right& b, bool dyad, Word verb, Space* space) {
    const auto count = std::max(a.size, b.size);
    if (!count || count > space->calls_left || space->depth >= call_depth_limit)
        return 0;
    auto out = space->take<Word>(count);
    if (!out)
        return 0;
    std::span<Word> items(out, count);
    auto method = mapping(verb, dyad, a, b);
    if (method.body) {
        PureCall frame(*space, verb);
        if (!map_items(a, b, dyad, items, [&](Word x, Word y) -> Word {
                if (!space->calls_left)
                    return 0;
                --space->calls_left;
                return frame.run(method.body, method.env, x, y);
            }))
            return 0;
    } else if (!map_items(a, b, dyad, items,
                          [&](Word x, Word y) { return hp_local_call(verb, x, y, space); }))
        return 0;
    return stacked(*space, out, count);
}

} // namespace

HAP_ENTRY Word hp_local_each(Word left, Word right, Word verb, Space* space) {
    EachInput a, b;
    if (!b.read(right, *space) || (left && !a.read(left, *space)) || (a.size && b.size && a.size != b.size))
        return 0;
    return each(a, b, bool(left), verb, space);
}

HAP_ENTRY Word hp_local_selected_each(Word data, Word selector, Word verb, Space* space) {
    const auto positions = object(selector, Layout::positions);
    SelectedInput b;
    if (!positions || !positions->size || positions->size > space->calls_left || !b.read(data, *space) ||
        b.repeat)
        return 0;
    // Selection precedes the first call. Even a bad final position
    // has priority over a fault from the first mapped cell.
    b.positions = static_cast<const uint32_t*>(positions->data);
    for (size_t i = 0; i < positions->size; ++i)
        if (b.positions[i] >= b.size)
            return 0;
    b.size = positions->size;
    return each(EachInput{}, b, false, verb, space);
}

// The compiler has proved the reducer only joins the opened operands
// with an optional literal delimiter. No user-defined call can occur.
HAP_ENTRY Word hp_local_glue(size_t length, Word data, const char* sep, Space* space) {
    const auto node = object(data, Layout::boxes);
    if (!node || !node->size)
        return 0;
    const auto items = boxes(*node).items;
    if (node->size == 1)
        return items[0];
    auto view = [&](size_t i, std::string_view& part) {
        auto box = object(items[i], Layout::box);
        return box && byte_span(*static_cast<const Word*>(box->data), part);
    };
    char* out = nullptr;
    size_t count = 0;
    auto reserve = [&](size_t size) {
        count = size;
        out = space->take<char>(std::max<size_t>(1, size));
        return out;
    };
    if (!join_byte_parts(node->size, {sep, length}, Space::span_limit, view, reserve) || !out)
        return 0;
    return enclose(*space, space->put(Layout::bytes, out, count));
}

HAP_ENTRY Word hp_local_tree(Word seed, Word data, Word options, Space* space) {
    const auto boxes = object(data, Layout::boxes);
    const auto params = object(options, Layout::fields);
    auto verb = field_value(options, "verb");
    if (seed || !verb || !params || params->size != 1 || !boxes || !boxes->size || boxes->size > 64)
        return 0;
    auto work = space->take<Word>(boxes->size);
    if (!work)
        return 0;
    std::copy_n(transient::boxes(*boxes).items, boxes->size, work);
    // Keep the source tree's breadth-first pair order. Carry an odd term
    // unmodified and never reassociate a user-defined reducer.
    for (size_t n = boxes->size; n > 1; n = (n + 1) / 2) {
        for (size_t i = 0; i + 1 < n; i += 2) {
            auto z = hp_local_call(verb, work[i], work[i + 1], space);
            if (!byte_box(z))
                return 0;
            work[i / 2] = z;
        }
        if (n % 2)
            work[n / 2] = work[n - 1];
    }
    return work[0];
}

HAP_ENTRY Word hp_local_sample_range(size_t width, Word count, Word, Space* space) {
    int64_t length;
    if (!number(count, length) || length < 0 || length > 65536 || width > 64)
        return 0;
    auto n = std::min(width, static_cast<size_t>(length));
    auto values = space->take<Word>(std::max<size_t>(n, 1));
    if (!values)
        return 0;
    for (size_t i = 0; i < n; ++i)
        values[i] = number_word(static_cast<int64_t>(i));
    return space->put(Layout::integers, values, n);
}
HAP_ENTRY Word hp_local_sample_gather(Word data, Word samples, const char* label, Space* space,
                                       Word length) {
    std::span<const TextItem> strings;
    int64_t n;
    auto path = object(samples, Layout::integers);
    if ((label && *label) || !path || !number(length, n) || n <= 0 || n > 64 ||
        path->size < (n == 1 ? 1u : 2u) || !strings_span(data, *space, strings))
        return 0;
    auto items = static_cast<const Word*>(path->data);
    auto start = number_value(items[0]);
    auto stride = n > 1 ? number_value(items[1]) - start : 0;
    if (start < 0 || static_cast<size_t>(start) >= strings.size() || stride < 0 ||
        (n > 1 && static_cast<size_t>(stride) >= strings.size()))
        return 0;
    auto out = space->take<TextItem>(n);
    if (!out)
        return 0;
    for (int64_t i = 0; i < n; ++i) {
        auto pos = static_cast<size_t>(start + i * stride);
        if (pos >= strings.size())
            return 0;
        out[i] = strings[pos];
    }
    return space->put(Layout::strings, out, n);
}
// The shape of a value always has one entry per axis, even when
// symbolic lengths make the dimension vector itself a form. Reject
// private scratch layouts that have no public shape.
HAP_ENTRY Word hp_local_shape_rank(Word, Word x, Word, Space*) {
    if (auto v = handle(x))
        return number_word(static_cast<int64_t>(v->shape.size()));
    if (auto node = node_of(x)) {
        auto layout = node->layout;
        if (vector_layout(layout) || layout == Layout::vector_form)
            return number_word(1);
        if (layout == Layout::byte_matrix)
            return number_word(2);
        if (layout == Layout::text || layout == Layout::box || layout == Layout::fields)
            return number_word(0);
        return 0;
    }
    return primitive_form(x) || primitive(x) ? number_word(0) : 0;
}
static size_t label_count(Word x) {
    auto v = handle(x);
    return v && named(v->shape) ? v->shape.size() : 0;
}
HAP_ENTRY Word hp_local_axis_count(Word, Word x, Word, Space*) {
    return number_word(static_cast<int64_t>(label_count(x)));
}

HAP_ENTRY Word hp_local_axes(Word, Word x, Word, Space* space) {
    auto v = handle(x);
    const auto n = label_count(x);
    auto labels = space->take<TextItem>(std::max<size_t>(1, n));
    if (!labels)
        return 0;
    for (size_t i = 0; i < n; ++i)
        if (!labels[i].assign(v->shape[i].name))
            return 0;
    return space->put(Layout::strings, labels, n);
}

HAP_ENTRY Word hp_local_shape(Word, Word x, Word, Space* space) {
    if (auto node = node_of(x); node && vector_layout(node->layout)) {
        auto n = space->take<Word>();
        if (!n)
            return 0;
        *n = number_word(node->size);
        return space->put(Layout::integers, n, 1);
    }
    auto v = handle(x);
    if (!v || v->form || v->shape.size() > 64)
        return 0;
    auto values = space->take<Word>(std::max<size_t>(1, v->shape.size()));
    if (!values)
        return 0;
    for (size_t i = 0; i < v->shape.size(); ++i) {
        auto n = v->shape[i].length;
        if (n > INT64_MAX || !(values[i] = number_word(static_cast<int64_t>(n))))
            return 0;
    }
    return space->put(Layout::integers, values, v->shape.size());
}

namespace {
Word where(Word x, Layout layout, Space& space) {
    std::string_view flags;
    if (!flags_span(x, flags) || flags.size() > 65536)
        return 0;
    return space.generate<uint32_t>(layout, flags.size(), [&](std::span<uint32_t> out) {
        size_t used = 0;
        for (size_t i = 0; i < flags.size(); ++i) {
            if (!flags[i])
                continue;
            if (used == out.size())
                return flags.npos;
            out[used++] = static_cast<uint32_t>(i);
        }
        return used;
    });
}
} // namespace

HAP_ENTRY Word hp_local_typed_where(Word target, Word x, Word, Space* space) {
    return scalar(target) == form_word(Kind::u32) ? where(x, Layout::indices, *space) : 0;
}

HAP_ENTRY Word hp_local_where(Word, Word x, Word, Space* space) {
    return where(x, Layout::positions, *space);
}

HAP_ENTRY Word hp_local_where_count(Word, Word x, Word, Space*) {
    std::string_view flags;
    if (!flags_span(x, flags))
        return 0;
    return number_word(std::count(flags.begin(), flags.end(), char{1}));
}

Word shift_indices(Word data, Word amount, Space& space, bool subtract) {
    auto node = object(data, Layout::indices);
    auto n = scalar(amount);
    if (!node || (n & (mask | wide_bit)) != index_tag)
        return 0;
    const auto delta = subtract ? -number_value(n) : number_value(n);
    auto first = static_cast<const uint32_t*>(node->data);
    auto out = space.take<uint32_t>(std::max<uint32_t>(node->size, 1));
    if (!out)
        return 0;
    for (size_t i = 0; i < node->size; ++i) {
        const auto value = first[i] + delta;
        if (value < 0 || value > UINT32_MAX)
            return 0;
        out[i] = static_cast<uint32_t>(value);
    }
    return space.put(Layout::indices, out, node->size);
}

HAP_ENTRY Word hp_local_ravel(Word, Word x, Word, Space* space) {
    if (auto rows = object(x, Layout::byte_matrix))
        return space->span(Layout::bytes, static_cast<const ByteMatrix*>(rows->data)->bytes);
    if (auto node = node_of(x); node && vector_layout(node->layout))
        return x;
    if (auto v = handle(x); v && vector(*v))
        return x;
    return 0;
}

// A homogeneous array of records with concrete primitive members can
// satisfy this anonymous vector pattern directly from its prototype.
// Unknown rank, axis names, variables and alternatives require conforms.
HAP_ENTRY Word hp_local_accepts(Word x, Word pattern, Word, Space*) {
    auto shape = object(pattern, Layout::vector_form);
    if (!shape)
        return 0;
    const auto fields = object(vector_element(*shape), Layout::fields);
    if (auto rows = object(x, Layout::rows))
        return fields ? accept_rows(*rows, *fields) : 0;
    auto data = handle(x);
    if (!data || !vector(*data) || !data->size() || data->kind != Kind::record || !data->payload)
        return 0;
    const auto& row = data->payload->element();
    if (!fields || row.kind != Kind::record || !row.form || !row.scalar())
        return 0;
    const auto& actual = row.get<Fields>();
    if (actual.size() != fields->size)
        return 0;
    const auto expected = static_cast<const Field*>(fields->data);
    size_t i = 0;
    for (const auto& [key, field] : actual) {
        if (field.kind == Kind::any || field.kind > Kind::unit || !field.form || !field.scalar() ||
            expected[i].key() != key || scalar(expected[i].value) != form_word(field.kind))
            return 0;
        ++i;
    }
    return yes;
}

Word column(const V& data, std::string_view key, Space& space) {
    if (!vector(data) || data.kind != Kind::record)
        return 0;
    // read_column only substitutes the outer shape. Borrow a matching
    // column directly, irrespective of its element kind or row count.
    if (columnar(data)) {
        const auto& columns = data.get<Columns>().values;
        const auto it = columns.find(key);
        if (it != columns.end() && it->second.shape == data.shape)
            return borrow(&it->second);
        return 0;
    }
    // Text views of individually stored rows are bounded by Space::take.
    // The full evaluator handles empty rows using the field prototype.
    if (!data.size())
        return 0;
    auto& cells = data.get<Cells>();
    if (cells.size() != data.size())
        return 0;
    auto out = space.take<TextItem>(cells.size());
    if (!out)
        return 0;
    for (size_t i = 0; i < cells.size(); ++i)
        if (!out[i].read(field_value(borrow(&cells[i]), key)))
            return 0;
    return space.put(Layout::strings, out, cells.size());
}
} // namespace hap::rt::transient
