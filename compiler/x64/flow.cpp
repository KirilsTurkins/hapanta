#include "x64/encoder.hpp"

#include <algorithm>
#include <cstring>

namespace hap::x64 {
// Keep branch handles independent of byte offsets while lowering. Calls
// and references to other functions remain COFF relocations.
size_t Encoder::branch(uint8_t condition) {
    if (condition && (condition & 0xf0) != 0x80)
        throw std::logic_error("invalid branch condition");
    jumps.push_back({bytes.size(), SIZE_MAX, condition});
    bytes.resize(jumps.back().end());
    return jumps.size();
}

void Encoder::resolve(size_t handle, size_t dest) {
    auto& jump = jumps.at(handle - 1);
    if (jump.to != SIZE_MAX)
        throw std::logic_error("branch resolved twice");
    jump.to = dest;
}

// Solve the simultaneous branch lengths before publishing a body,
// then remap all local targets and external relocations once.
void Encoder::finish() {
    if (jumps.empty())
        return;
    std::vector<size_t> saved(jumps.size() + 1);
    const auto preceding = [&](size_t old) {
        const auto it = std::lower_bound(jumps.begin(), jumps.end(), old,
                                         [](const Jump& j, size_t p) { return j.at < p; });
        if (old > bytes.size() || (it != jumps.begin() && (it - 1)->end() > old))
            throw std::logic_error("invalid local branch boundary");
        return obj::checked(static_cast<size_t>(it - jumps.begin()));
    };
    // Index the original destinations before changing any edge. This also
    // validates dead branches and avoids repeated searches during layout.
    for (auto& j : jumps) {
        j.preceding = preceding(j.to);
        if (j.preceding < jumps.size() && jumps[j.preceding].at == j.to)
            jumps[j.preceding].targeted = true;
    }
    const auto target = [&](const Jump& j) { return j.to - saved[j.preceding]; };
    // Adjacent jumps see the same flags. Keep the second instruction
    // intact if some other path can enter it with different flags.
    for (size_t i = 1; i < jumps.size(); ++i) {
        auto& a = jumps[i - 1];
        auto& b = jumps[i];
        if (!a.length || a.end() != b.at)
            continue;
        if (a.to == b.to && (!b.code || a.code == b.code)) {
            a.length = 0;
        } else if (!b.targeted) {
            if (!a.code || a.code == b.code) {
                b.length = 0;
            } else if (a.to == b.end() && (!b.code || (a.code ^ 1) == b.code)) {
                // Jcc next / JMP other / next: becomes J!cc other.
                a.code ^= 1;
                a.to = b.to;
                a.preceding = b.preceding;
                b.length = 0;
            }
        }
    }
    // Eliminate jumps to fallthrough, including arbitrarily long chains
    // of empty forward blocks. Work backwards so a successor is settled
    // when it is visited. A loop back to the same instruction stays live.
    size_t empty = bytes.size();
    for (auto it = jumps.rbegin(); it != jumps.rend(); ++it) {
        auto& j = *it;
        if (it == jumps.rbegin() || (it - 1)->at != j.end())
            empty = j.end();
        if (!j.length || (j.to > j.at && j.to <= empty))
            j.length = 0;
        else
            empty = j.at;
    }
    const auto offsets = [&] {
        for (size_t i = 0; i < jumps.size(); ++i) {
            const auto& j = jumps[i];
            saved[i + 1] = saved[i] + (j.end() - j.at - j.length);
        }
    };
    offsets();
    // Start at the smallest possible layout. Interlocking forward and
    // backward jumps may both fit even if neither can shrink in isolation.
    // Once a span is too long, expanding another jump cannot shorten it.
    struct Arc {
        size_t index;
        int room;
    };
    std::vector<Arc> live;
    live.reserve(jumps.size());
    std::vector<size_t> pending;
    auto widen = [&](size_t i) {
        auto& j = jumps[live[i].index];
        j.length = j.code ? 6 : 5;
        pending.push_back(i);
    };
    for (size_t i = 0; i < jumps.size(); ++i) {
        auto& j = jumps[i];
        const auto to = target(j);
        if (!j.length)
            continue;
        const auto end = j.at - saved[i] + 2;
        const auto distance = to >= end ? to - end : end - to;
        const auto limit = to >= end ? 127u : 128u;
        live.push_back({i, distance > limit ? -1 : int(limit - distance)});
        if (distance > limit)
            widen(live.size() - 1);
    }
    // A surviving short jump can cross at most 64 live instructions
    // of length >= 2. A widening therefore affects a bounded window
    // of candidates, even when it triggers a very long cascade.
    for (size_t q = 0; q < pending.size(); ++q) {
        const auto index = pending[q];
        const auto& change = jumps[live[index].index];
        const auto stop = std::min(live.size(), index + 65);
        for (size_t i = index > 64 ? index - 64 : 0; i < stop; ++i) {
            auto& arc = live[i];
            const auto& j = jumps[arc.index];
            if (j.length != 2)
                continue;
            if ((i < index && j.to > change.at) || (i > index && j.to <= change.at)) {
                arc.room -= int(change.length - 2);
                if (arc.room < 0)
                    widen(i);
            }
        }
    }
    if (!pending.empty())
        offsets();

    auto& refs = image[obj::Area::text].refs;
    for (auto it = refs.rbegin(); it != refs.rend() && it->offset >= jumps.front().at; ++it)
        it->offset = obj::checked(it->offset - saved[preceding(it->offset)]);
    size_t read = jumps.front().at, write = read;
    auto copy_until = [&](size_t end) {
        if (read != write && read != end)
            std::memmove(bytes.data() + write, bytes.data() + read, end - read);
        write += end - read;
    };
    for (const auto& j : jumps) {
        copy_until(j.at);
        read = j.end();
        if (!j.length)
            continue;
        const auto distance = int64_t(target(j)) - int64_t(write + j.length);
        if (j.length == 2) {
            if (distance < -128 || distance > 127)
                throw std::logic_error("short jump out of reach");
            bytes[write++] = j.code ? uint8_t(j.code - 0x10) : 0xeb;
            bytes[write++] = uint8_t(distance);
        } else {
            if (distance < INT32_MIN || distance > INT32_MAX)
                throw std::runtime_error("x64 branch out of reach");
            if (j.code) {
                bytes[write++] = 0x0f;
                bytes[write++] = j.code;
            } else
                bytes[write++] = 0xe9;
            for (unsigned i = 0; i < 4; ++i)
                bytes[write++] = uint8_t(uint32_t(distance) >> (8 * i));
        }
    }
    copy_until(bytes.size());
    bytes.resize(write);
    jumps.clear();
}
} // namespace hap::x64
