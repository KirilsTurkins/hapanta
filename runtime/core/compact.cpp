#include "core/value.hpp"

#include <algorithm>
#include <bit>
#include <mutex>
#include <utility>

namespace hap::rt {
namespace {
// A clipped column can share the immutable bytes without retaining
// the parent descriptor or any full-width view previously opened on it.
template <class T> struct Narrow {
    std::shared_ptr<const T[]> data;
    size_t count;
    Narrow slice(size_t offset, size_t n) const {
        return {{data, data.get() + offset}, n};
    }
};
} // namespace

// This is the primary storage for a column, independent of any algorithm.
// The logical element type, its checked operations and its external wire
// representation are still i32. A reader requiring a native pointer gets
// a stable read-only view, shared by all aliases and worker threads.
struct Storage::Compact {
    std::variant<Narrow<uint8_t>, Narrow<uint16_t>, Progression> lanes;
    mutable std::once_flag opened;
    mutable Data view = Ints{};

    template <class T> explicit Compact(T input) : lanes(std::move(input)) {}
};

Ints Storage::thaw(const Compact& column, size_t first, size_t count) {
    return std::visit(
        [=](const auto& words) -> Ints {
            const auto n = count == std::dynamic_extent ? size_t(words.count) : count;
            if (first > words.count || n > words.count - first)
                throw std::out_of_range("invalid compact range");
            if constexpr (std::is_same_v<std::decay_t<decltype(words)>, Progression>) {
                Ints cells(n);
                for (size_t i = 0; i < n; ++i)
                    cells[i] = words.at(uint32_t(first + i));
                return cells;
            } else {
                const auto* start = words.data.get() + first;
                return Ints(start, start + n);
            }
        },
        column.lanes);
}

int32_t Storage::compact_at(size_t i) const {
    const auto& column = *std::get<Frozen>(data);
    return std::visit(
        [i](const auto& words) -> int32_t {
            if (i >= words.count)
                throw std::out_of_range("element index out of bounds");
            if constexpr (std::is_same_v<std::decay_t<decltype(words)>, Progression>)
                return words.at(uint32_t(i));
            else
                return words.data[i];
        },
        column.lanes);
}

// A request for a copy does not need a permanent full-width view.
Ints Storage::copy_i32(size_t first, size_t count) const {
    if (const auto* column = std::get_if<Frozen>(&data))
        return thaw(**column, first, count);
    const auto& cells = std::get<Ints>(data);
    if (first > cells.size() || count > cells.size() - first)
        throw std::out_of_range("invalid integer range");
    return Ints(cells.begin() + first, cells.begin() + first + count);
}

std::shared_ptr<Storage> Storage::window_i32(size_t first, size_t count) const {
    const auto* column = std::get_if<Frozen>(&data);
    if (!column)
        return {};
    // Preserve the shared pointer view for large overlapping slices.
    // Small ones widen only their own range if a kernel requests it.
    return std::visit(
        [=, this](const auto& words) -> std::shared_ptr<Storage> {
            if (!count || first >= words.count || count > words.count - first)
                throw std::out_of_range("invalid compact range");
            if (words.count < compact_min || count > words.count / 4)
                return {};
            if constexpr (std::is_same_v<std::decay_t<decltype(words)>, Progression>) {
                return freeze({words.at(uint32_t(first)), words.step, uint32_t(count)});
            } else {
                Frozen part = std::allocate_shared<Compact>(detail::ObjectAllocator<Compact>{},
                                                            words.slice(first, count));
                auto result =
                    std::allocate_shared<Storage>(detail::ObjectAllocator<Storage>{}, std::move(part));
                result->upper = upper;
                return result;
            }
        },
        (*column)->lanes);
}

const Storage::Data& Storage::expanded(const Compact& column) {
    std::call_once(column.opened, [&] { column.view = thaw(column); });
    return column.view;
}

Ints Storage::detach(const Frozen& column) {
    // A copied Storage can still own the same frozen column. Only the
    // last writer may take the stable view, after synchronizing with
    // any earlier readers through the same once flag.
    if (column.use_count() != 1)
        return thaw(*column);
    expanded(*column);
    return std::move(std::get<Ints>(column->view));
}

const void* Storage::compact_data(unsigned bytes) const noexcept {
    const auto* p = std::get_if<Frozen>(&data);
    if (!p)
        return nullptr;
    if (bytes == 1) {
        auto* v = std::get_if<Narrow<uint8_t>>(&(*p)->lanes);
        return v ? v->data.get() : nullptr;
    }
    if (bytes == 2) {
        auto* v = std::get_if<Narrow<uint16_t>>(&(*p)->lanes);
        return v ? v->data.get() : nullptr;
    }
    return nullptr;
}

const Progression* Storage::progression() const noexcept {
    const auto* p = std::get_if<Frozen>(&data);
    return p ? std::get_if<Progression>(&(*p)->lanes) : nullptr;
}

namespace {
// A cheap rejection from three positions avoids inspecting the whole
// column twice in the usual irregular case. Only the complete proof
// permits discarding the input or replacing a load with arithmetic.
template <class U> std::optional<Progression> recognize(std::span<const U> input) {
    if (input.size() < Storage::progression_min || input.size() > INT32_MAX ||
        !std::in_range<int32_t>(input.front()) || !std::in_range<int32_t>(input[1]) ||
        !std::in_range<int32_t>(input.back()))
        return {};
    const auto first = int32_t(input.front());
    const auto step = int64_t(input[1]) - first;
    const auto count = uint32_t(input.size());
    if (!std::in_range<int32_t>(step) || int64_t(first) + step * (count - 1) != int64_t(input.back()))
        return {};
    // The verified endpoints bound every intermediate term. Check the
    // source in its original width, without truncating wide outliers.
    for (uint32_t i = 2; i + 1 < count; ++i)
        if (!std::cmp_equal(input[i], first + step * i))
            return {};
    return Progression{first, int32_t(step), count};
}
} // namespace

std::shared_ptr<Storage> Storage::freeze(Progression line) {
    Frozen column = std::allocate_shared<Compact>(detail::ObjectAllocator<Compact>{}, line);
    auto result = std::allocate_shared<Storage>(detail::ObjectAllocator<Storage>{}, std::move(column));
    const auto last = line.at(line.count - 1);
    if (std::min(line.first, last) >= 0) {
        const auto peak = uint32_t(std::max(line.first, last));
        result->upper = uint32_t((uint64_t{1} << std::bit_width(peak | 1)) - 1);
    }
    return result;
}

std::shared_ptr<Storage> Storage::indices_i32(uint32_t count) {
    if (count > uint32_t(INT32_MAX) + 1)
        throw std::logic_error("index progression exceeds signed i32");
    if (count >= progression_min)
        return freeze({0, 1, count});
    Ints cells(count);
    for (uint32_t i = 0; i < count; ++i)
        cells[i] = int32_t(i);
    return std::make_shared<Storage>(std::move(cells));
}

template <class U> std::shared_ptr<Storage> Storage::compact_i32(std::span<const U> input) {
    static_assert(std::is_integral_v<U> && std::numeric_limits<U>::digits > 31);
    if (auto line = recognize(input))
        return freeze(*line);
    if (input.size() < compact_min)
        return {};
    // Inspect a small prefix before allocating. A later wider element
    // widens the whole column or restores the ordered conversion path.
    // Converting a negative input to unsigned sets a high bit.
    uint64_t bits = 0;
    for (auto v : input.first(std::min<size_t>(64, input.size())))
        bits |= uint64_t(v);
    auto encode = [&]<class T>() -> std::shared_ptr<Storage> {
        auto words = std::make_shared_for_overwrite<T[]>(input.size());
        for (size_t i = 0; i < input.size(); ++i) {
            bits |= uint64_t(input[i]);
            words[i] = T(input[i]);
        }
        if (bits > std::numeric_limits<T>::max())
            return {};
        Frozen column = std::allocate_shared<Compact>(detail::ObjectAllocator<Compact>{},
                                                      Narrow<T>{std::move(words), input.size()});
        auto result = std::allocate_shared<Storage>(detail::ObjectAllocator<Storage>{}, std::move(column));
        result->upper = uint32_t((uint64_t{1} << std::bit_width(bits | 1)) - 1);
        return result;
    };
    if (bits <= UINT8_MAX)
        if (auto output = encode.template operator()<uint8_t>())
            return output;
    if (bits <= UINT16_MAX)
        return encode.template operator()<uint16_t>();
    return {};
}

template std::shared_ptr<Storage> Storage::compact_i32(std::span<const int64_t>);
template std::shared_ptr<Storage> Storage::compact_i32(std::span<const uint64_t>);
template std::shared_ptr<Storage> Storage::compact_i32(std::span<const uint32_t>);
} // namespace hap::rt
