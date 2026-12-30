#pragma once
#include "ir/byte_span.hpp"
#include "x64/loops/runs.hpp"
#include <cstring>

namespace hap::x64::loops {
class Spans : public Runs {
    using Span = ir::ByteSpan;
    // The string operations borrow only volatile registers. Arguments
    // are in RAX, RCX and RDX. The return value is always in RAX.
    void check_index(Reg i, unsigned port) {
        operand(0x3b, i, ports, int32_t(port * 16 + 8), none, 0, true);
        reject(0x87);
    }
    void room(unsigned port, Reg start, Reg n) {
        check_index(start, port);
        lea(r9, start, 0, n);
        check_index(r9, port);
    }
    void reserve_at(unsigned port, int32_t length) {
        check_index(ax, port);
        lea(r9, ax, length);
        check_index(r9, port);
    }

    void find_byte(const Span& op) {
        check_index(ax, op.src);
        load(r8, ports, int32_t(op.src * 16 + 8));
        size_t found = 0;
        if (vex) {
            wide = true;
            constant(0, [&](unsigned) { return uint32_t(op.delimiter) * 0x01010101u; });
            auto head = bytes.size();
            lea(dx, ax, 32);
            rr(0x39, dx, r8);
            auto few = branch(0x87);
            memop(0x74, 1, 1, 0, {r10, ax, 0, 0, {}});
            regop(0xd7, 1, cx, 0, 1);
            rr(0x85, cx, cx, false);
            auto empty = branch(0x84);
            emit({0x0f, 0xbc, 0xc9});
            rr(0x01, ax, cx);
            found = branch(0);
            here(empty);
            mov(ax, dx);
            resolve(branch(0), head);
            here(few);
            wide = false;
        }
        auto tail = bytes.size();
        rr(0x39, ax, r8);
        auto last = branch(0x83);
        operand(0x80, di, r10, 0, ax);
        byte(op.delimiter);
        auto match = branch(0x84);
        add(ax, 1);
        resolve(branch(0), tail);
        here(last);
        here(match);
        if (found)
            here(found);
    }
    void literal_bytes(const Span& op) {
        auto n = int32_t(op.text.size());
        reserve_at(op.dst, n);
        int32_t i = 0;
        if (vex && n >= 32) {
            obj::Bytes raw(op.text.begin(), op.text.end());
            auto data = image.constant(raw, 32);
            wide = true;
            emit({0x4c, 0x8d, 0x15});
            ref(data);
            for (; i + 32 <= n; i += 32) {
                Pack::load(0, {r10, -1, 0, unsigned(i), {}});
                Pack::store(0, {r11, ax, 0, unsigned(i), {}});
            }
            wide = false;
        }
        for (auto width : {8, 4, 2, 1})
            for (; i + width <= n; i += width) {
                uint64_t bits = 0;
                std::memcpy(&bits, op.text.data() + i, size_t(width));
                if (width == 8) {
                    imm(cx, bits);
                    store(cx, r11, i, ax);
                } else {
                    if (width == 2)
                        byte(0x66);
                    operand(width == 1 ? 0xc6 : 0xc7, ax, r11, i, ax);
                    for (int j = 0; j < width; ++j)
                        byte(uint8_t(bits >> (j * 8)));
                }
            }
        mov(ax, r9);
    }
    std::string decimal_tables;
    const std::string& decimal_data() {
        if (decimal_tables.empty()) {
            // A binary magnitude interval can contain at most one
            // decimal boundary. Store its threshold and larger length.
            obj::Bytes table, lengths;
            uint64_t power = 10;
            uint8_t digits = 1;
            for (unsigned bit = 0; bit < 64; ++bit) {
                if ((uint64_t{1} << bit) >= power) {
                    power *= 10;
                    ++digits;
                }
                obj::put64(table, power);
                lengths.push_back(digits + 1);
            }
            table.insert(table.end(), lengths.begin(), lengths.end());
            for (unsigned i = 0; i < 100; ++i) {
                table.push_back(uint8_t('0' + i / 10));
                table.push_back(uint8_t('0' + i % 10));
            }
            decimal_tables = image.constant(table, 64);
        }
        return decimal_tables;
    }
    void decimal_bytes(const Span& op) {
        check_index(ax, op.dst);
        rr(0x85, cx, cx);
        auto positive = branch(0x89);
        lea(r9, ax, 1);
        check_index(r9, op.dst);
        operand(0xc6, ax, r11, 0, ax);
        byte('-');
        mov(ax, r9);
        emit({0x48, 0xf7, 0xd9}); // unsigned magnitude, including -2^63
        here(positive);
        emit({0x4c, 0x8d, 0x15});
        ref(decimal_data());
        mov(dx, cx);
        arithmetic(1, dx, 1);
        emit({0x48, 0x0f, 0xbd, 0xd2}); // bsr rdx,rdx
        rex(false, r8, r10, dx);
        emit({0x0f, 0xb6});
        IntegerCode::address(r8, r10, 512, dx);
        operand(0x3b, cx, r10, 0, dx, 3, true);
        arithmetic(3, r8, 0); // sbb r8,0
        rr(0x01, r8, ax);
        check_index(r8, op.dst);
        mov(r9, r8);

        auto pair = [&] {
            rex(false, ax, r10, cx);
            emit({0x0f, 0xb7});
            IntegerCode::address(ax, r10, 576, cx, 1);
            byte(0x66);
            operand(0x89, ax, r11, -2, r8);
        };
        // ceil(2^70/100) has excess 76 after multiplication by 100.
        // 76*|x| < 2^70 for every signed 64-bit x. The high product
        // shifted by six therefore gives the exact quotient.
        auto loop = bytes.size();
        cmp(cx, 100);
        auto last = branch(0x82);
        imm(ax, 0xa3d70a3d70a3d70bull);
        emit({0x48, 0xf7, 0xe1, 0x48, 0xc1, 0xea, 0x06, 0x48, 0x6b, 0xc2, 100});
        rr(0x29, cx, ax);
        pair();
        sub(r8, 2);
        mov(cx, dx);
        resolve(branch(0), loop);
        here(last);
        cmp(cx, 10);
        auto one = branch(0x82);
        pair();
        auto done = branch(0);
        here(one);
        add(cx, '0');
        operand(0x88, cx, r11, -1, r8);
        here(done);
        mov(ax, r9);
    }
    // Compute the largest possible destination before writing, including
    // the second byte of the final overlapping store in an expansion.
    void expansion(const Span& op) {
        lea(r8, cx, 0, cx);
        room(op.dst, dx, r8);
        obj::Bytes map(sizeof(op.entries));
        std::memcpy(map.data(), op.entries.data(), map.size());
        emit({0x4c, 0x8d, 0x05});
        ref(image.constant(map, 64));
        rr(0x85, cx, cx);
        auto empty = branch(0x84);
        auto item = bytes.size();
        byte_at(ax, r10);
        load32(ax, r8, 0, ax, 2);
        byte(0x66);
        operand(0x89, ax, r11, 0, dx);
        shift(ax, 5, 16, false);
        rr(0x01, dx, ax);
        add(r10, 1);
        sub(cx, 1);
        resolve(branch(0x85), item);
        here(empty);
        mov(ax, dx);
    }

    void fill_bytes(const Span& op) {
        check_index(cx, op.dst);
        room(op.dst, ax, cx);
        cmp(dx, 255);
        reject(0x87);
        rr(0x85, cx, cx);
        auto empty = branch(0x84);
        auto item = bytes.size();
        operand(0x88, dx, r11, 0, ax);
        add(ax, 1);
        sub(cx, 1);
        resolve(branch(0x85), item);
        here(empty);
    }
    void transfer_bytes(const Span& op) {
        const bool compare = op.kind == Span::Kind::compare;
        if (!compare && op.src == op.dst) {
            rr(0x39, cx, dx);
            reject(0x87);
        }
        check_index(cx, op.src);
        rr(0x29, cx, ax);
        reject(0x82);
        rr(0x01, r10, ax);
        if (op.kind == Span::Kind::expand) {
            expansion(op);
            return;
        }
        room(op.dst, dx, cx);
        rr(0x01, r11, dx);
        std::vector<size_t> mismatches;
        zero(ax);
        if (vex) {
            wide = true;
            cmp(cx, 32);
            auto few = branch(0x82);
            auto tile = bytes.size();
            Pack::load(0, {r10, ax, 0, 0, {}});
            if (compare) {
                memop(0xef, 1, 1, 0, {r11, ax, 0, 0, {}});
                instruction(2, 0x17, false, 1, 0, 1);
                mismatches.push_back(branch(0x85));
            } else
                Pack::store(0, {r11, ax, 0, 0, {}});
            add(ax, 32);
            sub(cx, 32);
            cmp(cx, 32);
            resolve(branch(0x83), tile);
            here(few);
            wide = false;
        }
        rr(0x85, cx, cx);
        auto empty = branch(0x84);
        auto tail = bytes.size();
        byte_at(dx, r10, ax);
        if (compare) {
            operand(0x3a, dx, r11, 0, ax);
            mismatches.push_back(branch(0x85));
        } else
            operand(0x88, dx, r11, 0, ax);
        add(ax, 1);
        sub(cx, 1);
        resolve(branch(0x85), tail);
        here(empty);
        if (compare) {
            imm(ax, 1);
            auto matched = branch(0);
            for (auto fixup : mismatches)
                here(fixup);
            zero(ax);
            here(matched);
        } else
            mov(ax, r9);
    }

  protected:
    explicit Spans(obj::Image& os) : Runs(os) {}
    void byte_span(const Span& op) {
        if (op.reads())
            load(r10, ports, int32_t(op.src * 16));
        if (op.writes() || op.kind == Span::Kind::compare)
            load(r11, ports, int32_t(op.dst * 16));
        switch (op.kind) {
        case Span::Kind::encode_runs:
        case Span::Kind::decode_runs:
            codec(op);
            break;
        case Span::Kind::find:
            find_byte(op);
            break;
        case Span::Kind::literal:
            literal_bytes(op);
            break;
        case Span::Kind::decimal:
            decimal_bytes(op);
            break;
        case Span::Kind::expand:
        case Span::Kind::compare:
        case Span::Kind::copy:
            transfer_bytes(op);
            break;
        case Span::Kind::fill:
            fill_bytes(op);
            break;
        }
    }
};
} // namespace hap::x64::loops
