#pragma once
#include "ir/aggregate.hpp"
#include "x64/loops/queues.hpp"

namespace hap::x64::loops {
class Observations : public QueueFolds {
    using Aggregate = ir::Aggregate;
    void vector_bytes(unsigned v, uint8_t value) {
        constant(v, [&](unsigned) { return uint32_t(value) * 0x01010101u; });
    }
    void weights(const Aggregate& q) {
        // Decompose a 256-entry function by high nibble. A constant
        // row needs one entry in the first shuffle. An exceptional row
        // adds a masked shuffle on the low nibble. Dense arbitrary maps
        // retain their exact single-byte lookup.
        obj::Bytes high(16);
        std::vector<unsigned> exceptions;
        for (unsigned j = 0; j < 16; ++j) {
            auto row = q.weights.data() + j * 16;
            if (std::all_of(row, row + 16, [&](auto x) { return x == *row; }))
                high[j] = *row;
            else
                exceptions.push_back(j);
        }
        if (vex && exceptions.size() <= 3) {
            cmp(r8, 32);
            auto tail = branch(0x82);
            wide = true;
            auto lut = [&](unsigned v, const uint8_t* src) {
                obj::Bytes bytes32(32);
                for (unsigned j = 0; j < 32; ++j)
                    bytes32[j] = src[j % 16];
                Pack::load(v, Memory::constant(image.constant(bytes32, 32)));
            };
            vector_bytes(3, 15);
            regop(0xef, 1, 4, 4, 4);
            lut(5, high.data());
            regop(0xef, 1, 6, 6, 6);
            for (unsigned i = 0; i < exceptions.size(); ++i) {
                auto j = exceptions[i];
                lut(9 + 2 * i, q.weights.data() + j * 16);
                vector_bytes(10 + 2 * i, uint8_t(j));
            }
            auto group = bytes.size();
            sub(r8, 32);
            Pack::load(0, {r10, r8, 0, 0, {}});
            regop(0x71, 1, 2, 7, 0);
            byte(4); // vpsrlw
            regop(0xdb, 1, 7, 7, 3);
            regop(0xdb, 1, 0, 0, 3);
            instruction(2, 0x00, false, 1, 5, 7);
            for (unsigned i = 0; i < exceptions.size(); ++i) {
                instruction(2, 0x00, false, 8, 9 + 2 * i, 0);
                regop(0x74, 1, 2, 7, 10 + 2 * i);
                regop(0xdb, 1, 2, 2, 8);
                regop(0xeb, 1, 1, 1, 2);
            }
            regop(0xf6, 1, 1, 1, 4);
            regop(0xd4, 1, 6, 6, 1);
            cmp(r8, 32);
            resolve(branch(0x83), group);
            sum64(6, r9);
            wide = false;
            here(tail);
        }
        rr(0x85, r8, r8);
        auto done = branch(0x84);
        emit({0x4c, 0x8d, 0x1d});
        ref(image.constant(obj::Bytes(q.weights.begin(), q.weights.end()), 64));
        auto loop = bytes.size();
        byte_at(ax, r10, r8, -1);
        byte_at(ax, r11, ax);
        rr(0x01, r9, ax);
        sub(r8, 1);
        resolve(branch(0x85), loop);
        here(done);
    }
    void scale(Reg dst, unsigned value) {
        rex(true, dst, dst);
        byte(0x69);
        byte(0xc0 + 9 * (dst & 7));
        word(value);
    }
    void digits(const Aggregate& q) {
        // Distribute the exact sum over digit positions. A pair of
        // multiply-adds reduces each four digits to one integer. Sum
        // high and low groups separately so the final place weight is
        // applied once per batch, even when the answer exceeds 32 bits.
        if (vex && q.width <= 8 && std::has_single_bit(q.width)) {
            cmp(r8, 32);
            auto tail = branch(0x82);
            wide = true;
            vector_bytes(2, uint8_t(q.bias));
            vector_bytes(3, uint8_t(q.base - 1));
            constant(4, [&](unsigned) { return (q.base + 256) * 65537u; });
            constant(5, [&](unsigned) { return (q.width == 2 ? 1u : q.base * q.base) + 65536u; });
            constant(6, [](unsigned i) { return i % 2 ? 0u : UINT32_MAX; });
            for (auto v : {7u, 8u, 9u, 10u})
                regop(0xef, 1, v, v, v);
            auto start = bytes.size();
            sub(r8, 32);
            Pack::load(0, {r10, r8, 0, 0, {}});
            regop(0xf8, 1, 0, 0, 2);
            regop(0xde, 1, 7, 7, 0);
            if (q.width == 1) {
                regop(0xf6, 1, 0, 0, 8);
                regop(0xd4, 1, 9, 9, 0);
            } else {
                instruction(2, 0x04, false, 0, 0, 4); // vpmaddubsw
                regop(0xf5, 1, 0, 0, 5);
                regop(0xdb, 1, 1, 0, 6);
                regop(0x73, 1, 2, 0, 0);
                byte(32);
                regop(0xd4, 1, 9, 9, 1);
                unsigned other = q.width == 8 ? 10 : 9;
                regop(0xd4, 1, other, other, 0);
            }
            cmp(r8, 32);
            resolve(branch(0x83), start);
            regop(0xd8, 1, 7, 7, 3);
            instruction(2, 0x17, false, 7, 0, 7);
            reject(0x85);
            sum64(9, r9);
            if (q.width == 8) {
                sum64(10, ax);
                scale(r9, q.base * q.base * q.base * q.base);
                rr(0x01, r9, ax);
            }
            wide = false;
            here(tail);
        }
        rr(0x85, r8, r8);
        auto done = branch(0x84);
        auto group = bytes.size();
        sub(r8, int32_t(q.width));
        reject(0x82);
        zero(dx);
        for (unsigned j = 0; j < q.width; ++j) {
            byte_at(ax, r10, r8, int32_t(j));
            if (q.bias)
                sub(ax, int32_t(q.bias));
            cmp(ax, int32_t(q.base));
            reject(0x83);
            if (j)
                scale(dx, q.base);
            rr(0x01, dx, ax);
        }
        rr(0x01, r9, dx);
        rr(0x85, r8, r8);
        resolve(branch(0x85), group);
        here(done);
    }
    void packets(const Aggregate& q) {
        rr(0x85, r8, r8);
        auto empty = branch(0x84);
        lea(r8, r10, 0, r8, 2);
        auto run = bytes.size();
        lea(r11, r10, 4);
        std::vector<size_t> boundary;
        if (vex) {
            wide = true;
            replicate(0, {r10, -1, 0, 0, {}});
            auto scan = bytes.size();
            lea(dx, r11, 32);
            rr(0x39, dx, r8);
            auto few = branch(0x87);
            memop(0x76, 1, 1, 0, {r11, -1, 0, 0, {}});
            regop(0x50, 0, cx, 0, 1);
            arithmetic(6, cx, 255);
            auto mixed = branch(0x85);
            mov(r11, dx);
            resolve(branch(0), scan);
            here(mixed);
            emit({0x0f, 0xbc, 0xc9}); // bsf ecx,ecx
            lea(r11, r11, 0, cx, 2);
            boundary.push_back(branch(0));
            wide = false;
            here(few);
        }
        load32(ax, r10);
        auto rest = bytes.size();
        rr(0x39, r11, r8);
        boundary.push_back(branch(0x83));
        operand(0x3b, ax, r11);
        boundary.push_back(branch(0x85));
        add(r11, 4);
        resolve(branch(0), rest);
        for (auto j : boundary)
            here(j);
        mov(ax, r11);
        rr(0x29, ax, r10);
        shift(ax, 5, 2);
        sub(ax, 1);
        zero(dx);
        imm(cx, q.width);
        emit({0xf7, 0xf1});
        lea(r9, r9, 1, ax);
        mov(r10, r11);
        rr(0x39, r10, r8);
        resolve(branch(0x82), run);
        here(empty);
    }

  protected:
    explicit Observations(obj::Image& os) : QueueFolds(os) {}
    void observe(int32_t port, int32_t other, int32_t third, int32_t work, const Aggregate& op) {
        load(r8, ports, port + 8);
        load(r10, ports, port);
        zero(r9);
        switch (op.kind) {
        case Aggregate::Kind::queues:
            queues(op.fifo, other, work);
            break;
        case Aggregate::Kind::joint:
            joint(op.groups, work);
            break;
        case Aggregate::Kind::block_mean:
            block_mean(other, third, op.bias);
            break;
        case Aggregate::Kind::marks:
            marks();
            break;
        case Aggregate::Kind::shifts:
            shifts(op, other, third);
            break;
        case Aggregate::Kind::neighbors:
            neighbors(op, port, other, third, work);
            break;
        case Aggregate::Kind::integral_product:
            product(other);
            break;
        case Aggregate::Kind::prefix:
        case Aggregate::Kind::rise:
            scan(op);
            break;
        case Aggregate::Kind::indexed:
            indexed(port, other);
            break;
        case Aggregate::Kind::permuted:
            permuted(op, other, work);
            break;
        case Aggregate::Kind::reindexed:
            reindexed(port, other, third, work);
            break;
        case Aggregate::Kind::ranked:
            rank_keys(op, other, third, work);
            break;
        case Aggregate::Kind::grouped_max:
            grouped_max(port, other, work);
            break;
        case Aggregate::Kind::key_ranges:
            key_ranges(op, other, third, work);
            break;
        case Aggregate::Kind::periodic:
            periodic(op);
            break;
        case Aggregate::Kind::transpose:
            transposed(op, port);
            break;
        case Aggregate::Kind::weights:
            weights(op);
            break;
        case Aggregate::Kind::digits:
            digits(op);
            break;
        case Aggregate::Kind::packets:
            packets(op);
            break;
        }
        mov(ax, r9);
    }
};
} // namespace hap::x64::loops
