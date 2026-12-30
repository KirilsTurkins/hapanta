#pragma once

namespace hap::ir {
// A family of independent FIFO cursors over a packed sequence. The
// three event codes and all byte offsets come from the equations.
struct Queues {
    enum Field : unsigned {
        stock,
        pending,
        head,
        tail,
        used,
        shipped,
        cancelled,
        deliveries,
        elapsed,
        links,
        words
    };
    unsigned groups = 0, stride = 0, group = 0, kind = 0, amount = 0;
    unsigned push = 0, supply = 0, remove = 0, initial = 0;
    bool valid() const {
        return groups && groups <= 1024 && stride && stride <= 4096 && group < stride && kind < stride &&
               amount < stride && group != kind && group != amount && kind != amount && push <= 255 &&
               supply <= 255 && remove <= 255 && push != supply && push != remove && supply != remove &&
               initial <= (1u << 30);
    }
};
} // namespace hap::ir
