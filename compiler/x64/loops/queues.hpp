#pragma once
#include "x64/loops/joint.hpp"

namespace hap::x64::loops {
class QueueFolds : public Histograms {
    using Q = ir::Queues;
    static constexpr int32_t field(Q::Field f) {
        return 8 * int32_t(f);
    }
    void increase(Q::Field f, Reg by) {
        operand(0x01, by, bx, field(f), none, 0, true);
    }
    void advance(Q::Field f) {
        operand(0xff, ax, bx, field(f), none, 0, true);
    }

    // R9 is the event ordinal. Each outstanding entry uses its own
    // ordinal as an address. One word holds its remaining quantity
    // and the next ordinal, so arrival time needs no separate array.
    void pop(bool deliver) {
        load32(si, bx, field(Q::links));
        auto top = bytes.size();
        load32(dx, r12, 0, si, 3);
        auto age = [&](Reg qty) {
            if (deliver) {
                mov(cx, r9);
                rr(0x29, cx, si);
                rex(true, cx, qty);
                emit({0x0f, 0xaf});
                byte(0xc0 + ((cx & 7) << 3) + (qty & 7));
                increase(Q::elapsed, cx);
                advance(Q::deliveries);
            }
        };
        rr(0x39, di, dx);
        auto partial = branch(0x82);
        age(dx);
        advance(Q::head);
        zero(ax);
        store(ax, bx, field(Q::used));
        load32(si, r12, 4, si, 3);
        rr(0x29, di, dx);
        resolve(branch(0x85), top);
        auto done = branch(0);
        here(partial);
        age(di);
        rr(0x29, dx, di);
        store32(dx, r12, 0, si, 3);
        increase(Q::used, di);
        here(done);
        store32(si, bx, field(Q::links));
    }

    // If even a new request would be covered, the queue is empty
    // both before and after this event. A successful request advances
    // head and tail together, adds one delivery, and contributes no
    // delay. Only the balance affects the next event. Accumulate all
    // four deferred observations as (count << 32) + units.
    void immediate(const Q& q, std::vector<size_t>& next) {
        rr(0x39, bp, di);
        auto shortfall = branch(0x8c);
        rr(0x85, di, di);
        auto empty = branch(0x84);
        const auto first = std::min({q.push, q.remove, q.supply});
        const auto last = std::max({q.push, q.remove, q.supply});
        const bool dense = last - first == 2;
        if (dense) {
            if (first) {
                cmp(si, int32_t(first));
                reject(0x82);
            }
            cmp(si, int32_t(last));
            reject(0x87);
        }
        zero(ax);
        zero(dx);
        zero(cx);
        cmp(si, int32_t(q.push));
        emit({0x0f, 0x94, 0xc1}); // sete cl
        select32(4, dx, di);
        cmp(si, int32_t(q.supply));
        select32(4, ax, di);
        rr(0x29, ax, dx);
        if (!dense) {
            auto known = branch(0x85);
            cmp(si, int32_t(q.remove));
            reject(0x85);
            here(known);
        }
        rr(0x01, bp, ax);
        store(bp, bx, field(Q::stock));
        shift(cx, 4, 32);
        rr(0x09, cx, dx);
        increase(Q::pending, cx);
        next.push_back(branch(0));
        here(shortfall);
        here(empty);
    }

    void publish_immediate() {
        // With at most 2^22 events, 255 * count cannot carry into
        // the adjacent count. The linked backlog uses event ordinals
        // independently of the visible head and tail.
        load32(di, bx, field(Q::pending));
        load32(si, bx, field(Q::pending) + 4);
        store(dx, bx, field(Q::pending));
        increase(Q::shipped, di);
        for (auto target : {Q::head, Q::tail, Q::deliveries})
            increase(target, si);
    }

    // DI holds a positive event quantity. BP is the signed balance
    // before this event. Deferred requests and available units cannot
    // coexist after an exhaustive dispatch.
    void event(const Q& q, std::vector<size_t>& next, bool stocked) {
        byte_at(bx, r10, none, int32_t(q.group));
        if (q.groups < 256) {
            cmp(bx, int32_t(q.groups));
            next.push_back(branch(0x83));
        }
        static_assert(Q::words == 10);
        lea(bx, bx, 0, bx, 2);
        shift(bx, 4, 4);
        rr(0x01, bx, r11);
        byte_at(si, r10, none, int32_t(q.kind));
        byte_at(di, r10, none, int32_t(q.amount));
        load(bp, bx, field(Q::stock));
        if (stocked)
            immediate(q, next);
        cmp(si, int32_t(q.push));
        auto push = branch(0x84);
        cmp(si, int32_t(q.supply));
        auto replenish = branch(0x84);
        cmp(si, int32_t(q.remove));
        reject(0x85);

        // A removal can cancel at most the backlog.
        rr(0x85, bp, bp);
        next.push_back(branch(0x89));
        rr(0x85, di, di);
        next.push_back(branch(0x84));
        zero(cx);
        rr(0x29, cx, bp);
        rr(0x39, di, cx);
        select32(7, di, cx);
        increase(Q::stock, di);
        increase(Q::cancelled, di);
        pop(false);
        next.push_back(branch(0));

        here(replenish);
        rr(0x85, di, di);
        next.push_back(branch(0x84));
        lea(ax, bp, 0, di);
        store(ax, bx, field(Q::stock));
        rr(0x85, bp, bp);
        next.push_back(branch(0x89));
        rr(0x85, ax, ax);
        auto all = branch(0x8e);
        rr(0x29, di, ax);
        here(all);
        increase(Q::shipped, di);
        pop(true);
        next.push_back(branch(0));

        here(push);
        // A zero-size request can be observable in the next count.
        // Leave that case to the ordinary recurrence.
        rr(0x85, di, di);
        reject(0x84);
        advance(Q::tail);
        mov(ax, bp);
        rr(0x29, ax, di);
        store(ax, bx, field(Q::stock));
        rr(0x85, bp, bp);
        auto queued = branch(0x88);
        auto first = branch(0x84);
        advance(Q::deliveries);
        rr(0x85, ax, ax);
        auto split = branch(0x88);
        // One new order fully served at the current time. Its age
        // is zero and it need not enter the linked sequence at all.
        increase(Q::shipped, di);
        advance(Q::head);
        next.push_back(branch(0));
        here(split);
        increase(Q::shipped, bp);
        store(bp, bx, field(Q::used));
        rr(0x29, di, bp);
        here(first);
        store32(r9, bx, field(Q::links));
        auto finish = branch(0);
        here(queued);
        load32(ax, bx, field(Q::links) + 4);
        store32(r9, r12, 4, ax, 3);
        here(finish);
        store32(r9, bx, field(Q::links) + 4);
        store32(di, r12, 0, r9, 3);
    }

    void block(const Q& q, bool stocked) {
        auto top = bytes.size();
        std::vector<size_t> next;
        event(q, next, stocked);
        for (auto j : next)
            here(j);
        add(r10, int32_t(q.stride));
        add(r9, 1);
        rr(0x39, r9, r13);
        resolve(branch(0x82), top);
    }

    // Reconsider the schedule at block boundaries using just the
    // existing balances. Only the current event can establish whether
    // it has enough stock. A poor prediction cannot change any result.
    void dispatch(const Q& q) {
        const auto period = int32_t(std::clamp(q.groups * 32u, 256u, 8192u));
        auto phase = bytes.size();
        lea(r13, r9, period);
        rr(0x39, r13, r8);
        select32(7, r13, r8);
        rr(0x85, r9, r9);
        auto first = branch(0x84);
        mov(bx, r11);
        imm(cx, q.groups);
        zero(dx);
        auto tally = bytes.size();
        load(ax, bx, field(Q::stock));
        shift(ax, 5, 63);
        rr(0x01, dx, ax);
        add(bx, field(Q::words));
        sub(cx, 1);
        resolve(branch(0x85), tally);
        cmp(dx, int32_t(q.groups / 2));
        auto backlog = branch(0x87);
        here(first);
        block(q, true);
        auto finished = branch(0);
        here(backlog);
        block(q, false);
        here(finished);
        rr(0x39, r9, r8);
        resolve(branch(0x82), phase);
    }

  protected:
    explicit QueueFolds(obj::Image& os) : Histograms(os) {}
    void queues(const Q& q, int32_t data, int32_t work) {
        load(r11, ports, data);
        load(r12, ports, work);
        load(r8, ports, work + 8);
        // INT32 bounds cover the cumulative volume. With at most
        // 2^22 events, volume times age and all counters fit i64.
        cmp(r8, 1 << 22);
        reject(0x87);
        if (q.initial) {
            imm(ax, q.initial);
            mov(bx, r11);
            imm(cx, q.groups);
            auto clear = bytes.size();
            store(ax, bx, field(Q::stock));
            add(bx, field(Q::words));
            sub(cx, 1);
            resolve(branch(0x85), clear);
        }
        rr(0x85, r8, r8);
        auto empty = branch(0x84);
        dispatch(q);

        // Restore the two source projections of the signed balance.
        mov(bx, r11);
        imm(cx, q.groups);
        zero(dx);
        auto group = bytes.size();
        publish_immediate();
        load(ax, bx, field(Q::stock));
        rr(0x85, ax, ax);
        auto available = branch(0x89);
        store(dx, bx, field(Q::stock));
        emit({0x48, 0xf7, 0xd8});
        store(ax, bx, field(Q::pending));
        here(available);
        add(bx, field(Q::words));
        sub(cx, 1);
        resolve(branch(0x85), group);
        here(empty);
    }
};
} // namespace hap::x64::loops
