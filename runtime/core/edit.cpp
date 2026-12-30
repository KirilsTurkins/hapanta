#include "core/edit.hpp"
#include "common/byte_shape.hpp"
#include "core/byte_output.hpp"
#include "core/poll.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

namespace hap::rt::edits {
const Rule* scalar_rule(const V& fn, Kind kind) {
    if (fn.kind != Kind::verb || !fn.scalar() || fn.form)
        return nullptr;
    auto& impl = *fn.get<Closure>();
    if (impl.operation || impl.request || impl.rules.size() != 1)
        return nullptr;
    auto& rule = impl.rules.front();
    if (rule.dyad || rule.effect || rule.residual || rule.returns.form || rule.replay_first || !rule.rcell ||
        !rule.right.scalar() || !rule.right.form || rule.right.kind != kind)
        return nullptr;
    if (kind == Kind::u8 && rule.bytes.kernel &&
        ByteShape::read(rule.bytes.dimensions).mode == ByteMode::value)
        return &rule;
    if ((kind == Kind::i32 || floating(kind)) && rule.kernel && rule.family == Family::map && !rule.broadcast)
        return &rule;
    return nullptr;
}

namespace {
template <class T, class Edit> V rewrite(const V& data, size_t n, Edit edit) {
    const auto& input = data.get<std::vector<T>>();
    V result;
    if constexpr (std::is_same_v<T, uint8_t>)
        result = byte_output(Kind::u8, data.shape);
    else
        result = allocate(form(data.kind), data.shape);
    auto& output = result.write<std::vector<T>>();
    for (size_t end = n; end;) {
        const auto count = poll_tasks ? std::min<size_t>(end, 16384) : end;
        end -= count;
        if (edit(input.data() + end, output.data() + end, count))
            return {};
        if (poll_tasks)
            poll_tasks();
    }
    if (input.size() != n)
        std::memcpy(output.data() + n, input.data() + n, (input.size() - n) * sizeof(T));
    return result;
}
} // namespace

V prefix(const V& input, size_t n, ByteKernel bytes, Map numeric) {
    if (input.kind == Kind::u8 && bytes)
        return rewrite<uint8_t>(input, n, bytes);
    if (!numeric)
        return {};
    if (input.kind == Kind::i32)
        return rewrite<int32_t>(input, n, [&](auto src, auto dst, size_t count) {
            return std::bit_cast<Checked>(numeric)(nullptr, src, dst, count);
        });
    auto edit = [&](auto src, auto dst, size_t count) {
        std::bit_cast<PartitionMap>(numeric)(nullptr, src, dst, count, count);
        return false;
    };
    if (input.kind == Kind::f32)
        return rewrite<float>(input, n, edit);
    if (input.kind == Kind::f64)
        return rewrite<double>(input, n, edit);
    return {};
}
} // namespace hap::rt::edits
