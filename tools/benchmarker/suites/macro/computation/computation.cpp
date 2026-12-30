#include <deque>

namespace fulfillment {
struct StockEvent {
    int kind, sku, units, time;
    static StockEvent read(const uint8_t* p, int time) {
        return {p[0], p[1], p[2], time};
    }
};
struct Purchase {
    int placed, remaining;
    int take(int requested) {
        int units = std::min(requested, remaining);
        remaining -= units;
        return units;
    }
};
struct Shipment {
    int units, age;
};

struct DeliveryStats {
    int shipped = 0, cancelled = 0, deliveries = 0;
    long long wait = 0;
    void ship(Shipment item) {
        shipped += item.units;
        ++deliveries;
        wait += 1LL * item.units * item.age;
    }
};

class Inventory {
    std::deque<Purchase> orders;
    DeliveryStats stats;
    int stock = 12, pending = 0;
    void consume(int amount, int time, bool cancel) {
        while (amount > 0 && !orders.empty()) {
            auto& first = orders.front();
            int units = first.take(amount);
            if (cancel)
                stats.cancelled += units;
            else {
                stats.ship({units, time - first.placed});
                stock -= units;
            }
            amount -= units;
            pending -= units;
            if (first.remaining == 0)
                orders.pop_front();
        }
    }

  public:
    void apply(StockEvent event) {
        switch (event.kind) {
        case 0:
            stock += event.units;
            break;
        case 1:
            orders.push_back({event.time, event.units});
            pending += event.units;
            break;
        case 2:
            consume(event.units, event.time, true);
            break;
        }
        consume(stock, event.time, false);
    }
    void report(Output& out, int sku) const {
        int reorder = std::max(0, 20 + pending - stock);
        rowf(&out, "%d,%d,%d,%d,%d,%d,%zu,%d,%lld\n", sku, stock, pending, stats.shipped, stats.cancelled,
             reorder, orders.size(), stats.deliveries, stats.wait);
    }
};

class Warehouse {
    std::array<Inventory, 16> products;

  public:
    void replay(std::span<const uint8_t> data) {
        for (size_t i = 0; i < data.size(); i += 3) {
            auto event = StockEvent::read(data.data() + i, int(i / 3));
            products[event.sku].apply(event);
        }
    }
    Output replenishment() const {
        Output result = "sku,onhand,pending,shipped,cancelled,reorder,open,deliveries,wait\n";
        for (int sku = 0; sku < 16; sku++)
            products[sku].report(result, sku);
        return result;
    }
};
} // namespace fulfillment

static Output computation(const Data* d) {
    fulfillment::Warehouse warehouse;
    warehouse.replay({d->raw, size_t(d->na)});
    return warehouse.replenishment();
}
