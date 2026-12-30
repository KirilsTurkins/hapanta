#include "common/loop.hpp"
#include "common/integer_slot.hpp"
#include "core/algorithm.hpp"
#include "core/reduction.hpp"
#include "core/fixed.hpp"
#include "core/inputs.hpp"
#include "core/poll.hpp"
#include "array/scalar.hpp"
#include "array/columns.hpp"
#include "core/slice.hpp"

#include <array>
#include <charconv>
#include <cstring>

namespace hap::rt {
namespace {
using Type = loop::Element;
using Execute = bool (HAPANTA_CALL *)(const loop::Frame*, int64_t*);
constexpr Kind kind(Type type) {
    switch (type) {
    case Type::integer:
        return Kind::integer;
    case Type::i32:
        return Kind::i32;
    case Type::i64:
        return Kind::i64;
    case Type::u8:
        return Kind::u8;
    case Type::flag:
        return Kind::flag;
    case Type::f64:
        return Kind::f64;
    }
    throw std::logic_error("unknown loop element");
}
struct Arguments : loop::Frame {
    template <class Convert> bool connect(unsigned index, P x, Type type, unsigned rank, Convert convert) {
        if (!x || x->kind != kind(type) || x->shape.size() != rank || named(x->shape) ||
            x->size() > INT32_MAX)
            return false;
        auto& dst = ports[index];
        upper[index] = UINT32_MAX;
        if (type == Type::i32 && rank) {
            const auto* part = borrowed(*x);
            const auto& base = part ? part->owner : x->payload;
            upper[index] = base->i32_upper();
            auto* sequence = base->progression();
            set_ascending(index, sequence && sequence->step == 1);
        }
        if (rank) {
            if (rank == 2) {
                if (x->shape.front().length > INT32_MAX)
                    return false;
                height[index] = int64_t(x->shape.front().length);
            }
            dst.value = int64_t(x->size());
            if (type != Type::integer) {
                dst.data = input_data(*x);
                return true;
            }
            return convert(dst);
        }
        dst.data = nullptr;
        switch (type) {
        case Type::f64:
            return false;
        case Type::integer:
            return elements<Exact>(*x).front().n.fits_signed(dst.value);
        case Type::i32:
            dst.value = elements<int32_t>(*x).front();
            break;
        case Type::i64:
            dst.value = elements<int64_t>(*x).front();
            break;
        case Type::u8:
        case Type::flag:
            dst.value = elements<uint8_t>(*x).front();
            break;
        }
        return true;
    }
};
struct Workspace : Arguments {
    // A scalar reduction over borrowed buffers needs no container
    // setup. Materialize the owners on the first private allocation.
    using Words = std::vector<int64_t>;
    using Output = std::unique_ptr<uint8_t[]>;
    using Storage = std::variant<Words, Ints, Bytes, Output>;
    std::optional<std::array<Storage, loop::port_limit>> buffers;
    template <class T> std::vector<T>& allocate(unsigned index, size_t count) {
        if (!buffers)
            buffers.emplace();
        return (*buffers)[index].emplace<std::vector<T>>(count);
    }
    uint64_t remaining = uint64_t{1} << 26;
    P table(int64_t rows, unsigned columns, Site wire) {
        const auto& cells = ports[uint8_t(*wire++)];
        auto bytes = bool(*wire++);
        if (rows < 0 || rows > cells.value / columns)
            return nullptr;
        auto take = [&] {
            std::string_view x(wire);
            wire += x.size() + 1;
            return x;
        };
        auto prefix = take(), between = take(), separator = take(), suffix = take();
        auto width = uint64_t(columns) * (20 + separator.size()) + between.size();
        if (uint64_t(rows) > remaining / width)
            return nullptr;
        std::string out(prefix);
        out.reserve(prefix.size() + suffix.size() + size_t(rows) * width);
        auto p = static_cast<const int64_t*>(cells.data);
        for (int64_t i = 0; i < rows; ++i) {
            if (i)
                out += between;
            for (unsigned j = 0; j < columns; ++j) {
                if (j)
                    out += separator;
                char field[24];
                auto end = std::to_chars(field, field + sizeof(field), *p++).ptr;
                out.append(field, end);
            }
        }
        out += suffix;
        return keep(bytes ? byte_vector(out) : text(std::move(out)));
    }
    bool column(unsigned index, P x, Type type, unsigned rank) {
        return connect(index, x, type, rank, [&](loop::Port& dst) {
            if (x->size() > remaining / 8)
                return false;
            remaining -= x->size() * 8;
            auto& out = allocate<int64_t>(index, x->size());
            size_t i = 0;
            for (auto& q : elements<Exact>(*x))
                if (!q.n.fits_signed(out[i++]))
                    return false;
            dst.data = out.data();
            return true;
        });
    }
    bool reserve(unsigned index, Site& wire) {
        upper[index] = UINT32_MAX;
        auto tag = uint8_t(*wire++);
        auto type = Type(tag & 63);
        auto source = uint8_t(*wire++);
        auto scale = uint8_t(*wire++);
        uint32_t base;
        std::memcpy(&base, wire, 4);
        wire += 4;
        uint32_t divisor;
        std::memcpy(&divisor, wire, 4);
        wire += 4;
        if (!divisor)
            return false;
        auto n = scale ? ports[source].value : 0;
        if (n < 0 || n > INT32_MAX)
            return false;
        auto count = base + (uint64_t(n) / divisor) * scale;
        if (tag & 128) {
            uint32_t minimum, maximum;
            std::memcpy(&minimum, wire, 4);
            std::memcpy(&maximum, wire + 4, 4);
            wire += 8;
            if (count < minimum || count > maximum) {
                ports[index] = {};
                return true;
            }
        }
        unsigned width = type == Type::integer || type == Type::i64 ? 8u : type == Type::i32 ? 4u : 1u;
        if (count > remaining / width)
            return false;
        remaining -= count * width;
        const void* data;
        // A certified sink is never read by the body. The successful
        // result owns a complete prefix, so large unused capacity need
        // not be zeroed, copied or retained in the returned vector.
        if ((tag & 64) && type == Type::u8 && count >= 65536) {
            if (!buffers)
                buffers.emplace();
            data = (*buffers)[index].emplace<Output>(std::make_unique_for_overwrite<uint8_t[]>(count)).get();
        } else if (width == 8)
            data = allocate<int64_t>(index, count).data();
        else if (width == 4)
            data = allocate<int32_t>(index, count).data();
        else
            data = allocate<uint8_t>(index, count).data();
        ports[index] = {data, int64_t(count)};
        return true;
    }
};
// Each returned space has a unique owner, checked in LoopPlan::valid.
// Publish only the accepted prefix of each after all native writes.
V vector_output(Type type, const loop::Port& column, size_t length, Workspace::Storage* final) {
    auto shape = vector_shape(length);
    if (type == Type::integer) {
        Numbers values;
        values.reserve(length);
        auto p = static_cast<const int64_t*>(column.data);
        for (size_t i = 0; i < length; ++i)
            values.emplace_back(p[i]);
        return stored(Kind::integer, std::move(values), std::move(shape));
    }
    auto transfer = [&]<class T>() {
        std::vector<T> out;
        if (final) {
            out = std::move(std::get<std::vector<T>>(*final));
            out.resize(length);
        } else if (length) {
            auto p = static_cast<const T*>(column.data);
            out.assign(p, p + length);
        }
        return stored(kind(type), std::move(out), std::move(shape));
    };
    if (type == Type::i32)
        return transfer.operator()<int32_t>();
    if (type == Type::i64)
        return transfer.operator()<int64_t>();
    return transfer.operator()<uint8_t>();
}
// Assemble nested fields only after every column is known to fit.
// Leave the common scalar and single-vector paths allocation free here.
struct Result {
    Fields fields;
    std::map<std::string, Result, std::less<>> children;
    V finish() {
        for (auto& [key, child] : children)
            fields.emplace(key, child.finish());
        return record(std::move(fields));
    }
};
V number(Type type, int64_t x) {
    if (type == Type::integer)
        return integer(x);
    if (type == Type::flag)
        return flag(x != 0);
    return fixed_literal(kind(type), uint64_t(x));
}
bool workspace_method(Execute run, Site descriptor, P left, P right, IntegerSlot& answer);
} // namespace

// All projections borrow the live arguments of this invocation. The
// descriptor begins with a code displacement and the verified kernel kind.
// A loop then carries a result form and sorted column projections.
bool run_scalar(ScalarMethod descriptor, P left, P right, IntegerSlot& answer) {
    int32_t displacement;
    std::memcpy(&displacement, descriptor, sizeof(displacement));
    descriptor += sizeof(displacement);
    const auto address = uintptr_t(descriptor) + uintptr_t(intptr_t(displacement));
    const auto entry = ScalarEntry(uint8_t(*descriptor++));
    if (entry == ScalarEntry::moments) {
        auto input = projected(left, right, descriptor);
        if (!input || input->kind != Kind::i32 || input->shape.size() != 1 || named(input->shape) ||
            input->size() < 32)
            return false;
        int32_t result;
        if (!reduce_i32(reinterpret_cast<Checked>(address), *input, &result, input->size()))
            return false;
        answer = IntegerSlot::i32(result);
        return true;
    }
    if (entry == ScalarEntry::statistics)
        return statistics_method(address, descriptor, left, right, answer);
    auto run = reinterpret_cast<Execute>(address);
    if (entry == ScalarEntry::columns) {
        if (!right || right->form || right->kind != Kind::record || !right->scalar())
            return false;
        const auto* fields = right->payload ? right->payload->get_if<Fields>() : nullptr;
        if (!fields)
            return false;
        if (fields->size() <= 2u * uint8_t(*descriptor) + 4)
            return columns::invoke(run, descriptor, right->payload, *fields, answer);
    } else if (entry != ScalarEntry::loop)
        return false;
    return workspace_method(run, descriptor, left, right, answer);
}

namespace {
// Keep scratch owners and general projections off the stack of a
// direct column call. Only this entry can require temporary buffers.
bool workspace_method(Execute run, Site descriptor, P left, P right, IntegerSlot& answer) {
    const auto count = uint8_t(*descriptor++);
    const auto result_type = Type(*descriptor++);
    const auto spaces = uint8_t(*descriptor++);
    const Fields* row = nullptr;
    Fields::const_iterator cursor;
    unsigned previous = 0;
    Workspace frame;
    for (unsigned i = 0; i < count; ++i) {
        auto slot = uint8_t(*descriptor++);
        auto root = uint8_t(*descriptor++);
        auto size = uint8_t(*descriptor++);
        auto tag = uint8_t(*descriptor++);
        auto arg = root == 2 ? left : right;
        if (!arg || arg->form)
            return false;
        if (size) {
            if (previous != root) {
                if (arg->kind != Kind::record || !arg->scalar())
                    return false;
                row = &arg->get<Fields>();
                cursor = row->begin();
                previous = root;
            }
            const std::string_view key(descriptor, size);
            if (row->size() > 2u * count + 4)
                cursor = row->find(key);
            else {
                for (; cursor != row->end(); ++cursor) {
                    const auto cmp = cursor->first.compare(key);
                    if (cmp == 0)
                        break;
                    if (cmp > 0)
                        return false;
                }
            }
            if (cursor == row->end() || cursor->second.form)
                return false;
            arg = &cursor->second;
            descriptor += size;
        }
        if (!frame.column(slot, arg, Type(tag & 63), tag >> 6))
            return false;
    }
    for (unsigned i = 0; i < spaces; ++i)
        if (!frame.reserve(count + i, descriptor))
            return false;
    int64_t value;
    if (!run(&frame, &value))
        return false;
    if (result_type == Type::integer)
        answer = {nullptr, value};
    else if (result_type == Type::i32)
        answer = IntegerSlot::i32(int32_t(value));
    else
        answer = {keep(number(result_type, value)), 0};
    return true;
}

} // namespace

// The wire contains field projections and storage dimensions only.
// Control flow and arithmetic are entirely in the generated object.
HAP_ENTRY P hp_try_loop(P left, P right, Execute run, Site site, uint64_t layout, Site wire) {
    return at(site, [&]() -> P {
        if (arena.depth + 64 >= call_depth_limit || (poll_tasks && ((layout >> 24) & 1)))
            return nullptr;
        Workspace frame;
        auto count = uint8_t(layout);
        auto spaces = uint8_t(layout >> 8);
        auto results = uint8_t(layout >> 16);
        for (unsigned i = 0; i < count; ++i) {
            auto source = projected(left, right, wire);
            auto tag = uint8_t(*wire++);
            if (!frame.column(i, source, Type(tag & 63), tag >> 6))
                return nullptr;
        }
        for (unsigned i = 0; i < spaces; ++i)
            if (!frame.reserve(count + i, wire))
                return nullptr;
        int64_t values[loop::result_limit];
        if (!run(&frame, values))
            return nullptr;
        if (auto columns = unsigned(layout >> 32))
            return frame.table(values[0], columns, wire + 2);
        if (results == 1 && !wire[1] && !(uint8_t(*wire) & 0x80))
            return keep(number(Type(*wire), values[0]));
        Result out;
        for (unsigned i = 0; i < results; ++i) {
            const auto code = uint8_t(*wire++);
            auto type = Type(code & 0x3f);
            auto* target = &out;
            if (code & 0x40) {
                auto depth = uint8_t(*wire++);
                for (unsigned j = 0; j < depth; ++j) {
                    std::string key(wire);
                    wire += key.size() + 1;
                    target = &target->children[std::move(key)];
                }
            }
            std::string name(wire);
            wire += name.size() + 1;
            V value;
            if (code & 0x80) {
                auto port = uint8_t(*wire++);
                auto& column = frame.ports[port];
                if (values[i] < 0 || values[i] > column.value)
                    return nullptr;
                // A tiny output from a large workspace must not keep
                // the entire workspace alive for its remaining lifetime.
                bool transfer = frame.buffers && column.value && column.value <= values[i] * 2 + 256 &&
                                !std::holds_alternative<Workspace::Output>((*frame.buffers)[port]);
                value = vector_output(type, column, size_t(values[i]),
                                      transfer ? &(*frame.buffers)[port] : nullptr);
            } else
                value = number(type, values[i]);
            if (name.empty())
                return keep(std::move(value));
            target->fields.emplace(std::move(name), std::move(value));
        }
        return keep(out.finish());
    });
}
} // namespace hap::rt
