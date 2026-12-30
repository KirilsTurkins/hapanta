#pragma once

#include "core/value.hpp"

#include <thread>
#include <type_traits>

namespace hap::rt::detail {
// Reuse a large allocation only after the last result, slice or closure
// has released it. Each worker may retain one text buffer, one byte buffer
// and one other numeric vector. The numeric slot changes type only by
// destroying its previous contents. Cross-thread releases skip the cache.
using WordBuffer =
    std::variant<Ints, Singles, Doubles, std::vector<int8_t>, std::vector<int16_t>, std::vector<int64_t>,
                 std::vector<uint16_t>, std::vector<uint32_t>, std::vector<uint64_t>>;
template <class Pool> struct Spare {
    const std::thread::id thread = std::this_thread::get_id();
    Pool buffer;
    static const std::shared_ptr<Spare>& local() {
        thread_local const auto slot = std::make_shared<Spare>();
        return slot;
    }
};
template <class Container> class Generated final : public Storage {
    using Buffer = std::conditional_t<std::is_same_v<Container, Strings>, std::string, Container>;
    using Slot =
        Spare<std::conditional_t<std::is_same_v<Container, Strings> || std::is_same_v<Container, Bytes>,
                                 Buffer, WordBuffer>>;
    static constexpr size_t threshold = 16 * 1024;
    static constexpr size_t limit = 4 * 1024 * 1024;
    std::weak_ptr<Slot> owner;

    static Buffer& buffer(Container& result) {
        if constexpr (std::is_same_v<Container, Strings>)
            return result.front();
        else
            return result;
    }

  public:
    Generated(size_t n, const std::shared_ptr<Slot>& slot) : Storage(Container{}), owner(slot) {
        auto& contents = std::get<Container>(edit());
        if constexpr (std::is_same_v<Container, Strings>)
            contents.emplace_back();
        auto& dst = buffer(contents);
        if constexpr (std::is_same_v<decltype(slot->buffer), Buffer>) {
            if (slot->buffer.capacity() >= n)
                dst.swap(slot->buffer);
        } else if (auto* saved = std::get_if<Buffer>(&slot->buffer); saved && saved->capacity() >= n) {
            dst.swap(*saved);
        }
        dst.resize(n);
    }
    ~Generated() {
        auto slot = owner.lock();
        if (!slot || slot->thread != std::this_thread::get_id())
            return;
        auto contents = std::get_if<Container>(&edit());
        if (!contents)
            return;
        if constexpr (std::is_same_v<Container, Strings>)
            if (contents->size() != 1)
                return;
        auto& item = buffer(*contents);
        if (eligible(item.capacity())) {
            if constexpr (std::is_same_v<decltype(slot->buffer), Buffer>)
                slot->buffer.swap(item);
            else
                slot->buffer.template emplace<Buffer>(std::move(item));
        }
    }
    static bool eligible(size_t size) {
        constexpr auto bytes = sizeof(typename Buffer::value_type);
        return size >= threshold / bytes && size <= limit / bytes;
    }
    static std::shared_ptr<Storage> acquire(size_t size) {
        return std::make_shared<Generated>(size, Slot::local());
    }
};
} // namespace hap::rt::detail
