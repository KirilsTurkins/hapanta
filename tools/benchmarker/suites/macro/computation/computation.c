typedef struct {
    int kind, sku, units, time;
} StockEvent;
typedef struct {
    int placed, remaining;
} Purchase;
typedef struct {
    Purchase* items;
    int head, size, capacity;
} OrderQueue;
typedef struct {
    int units, age;
} Shipment;
typedef struct {
    int shipped, cancelled, deliveries;
    long long wait;
} DeliveryStats;
typedef struct {
    OrderQueue orders;
    DeliveryStats stats;
    int stock, pending;
} Inventory;
typedef struct {
    Inventory products[16];
} Warehouse;

static void orders_add(OrderQueue* q, Purchase purchase) {
    if (q->size == q->capacity) {
        int next = q->size ? 2 * q->size : 8;
        Purchase* buffer = allocate(next, sizeof(Purchase));
        for (int i = 0; i < q->size; i++)
            buffer[i] = q->items[(q->head + i) % q->capacity];
        free(q->items);
        q->head = 0;
        q->capacity = next;
        q->items = buffer;
    }
    q->items[(q->head + q->size++) % q->capacity] = purchase;
}

static void record_shipment(DeliveryStats* stats, Shipment item) {
    stats->shipped += item.units;
    ++stats->deliveries;
    stats->wait += 1LL * item.units * item.age;
}

static void inventory_consume(Inventory* product, int amount, int time, int cancel) {
    OrderQueue* q = &product->orders;
    while (amount > 0 && q->size > 0) {
        Purchase* first = &q->items[q->head];
        int units = amount < first->remaining ? amount : first->remaining;
        if (cancel)
            product->stats.cancelled += units;
        else {
            Shipment item = {units, time - first->placed};
            record_shipment(&product->stats, item);
            product->stock -= units;
        }
        product->pending -= units;
        amount -= units;
        first->remaining -= units;
        if (first->remaining == 0) {
            q->head = (q->head + 1) % q->capacity;
            --q->size;
        }
    }
}

static void inventory_apply(Inventory* product, StockEvent event) {
    switch (event.kind) {
    case 0:
        product->stock += event.units;
        break;
    case 1: {
        Purchase purchase = {event.time, event.units};
        orders_add(&product->orders, purchase);
        product->pending += event.units;
        break;
    }
    case 2:
        inventory_consume(product, event.units, event.time, 1);
        break;
    }
    inventory_consume(product, product->stock, event.time, 0);
}

static void warehouse_replay(Warehouse* w, const Data* d) {
    for (int i = 0; i < 16; ++i)
        w->products[i].stock = 12;
    for (int i = 0; i < d->na; i += 3) {
        StockEvent event = {d->raw[i], d->raw[i + 1], d->raw[i + 2], i / 3};
        inventory_apply(&w->products[event.sku], event);
    }
}

static Output warehouse_replenishment(const Warehouse* w) {
    Output out = {0};
    rowf(&out, "sku,onhand,pending,shipped,cancelled,reorder,open,deliveries,wait\n");
    for (int sku = 0; sku < 16; sku++) {
        const Inventory* p = &w->products[sku];
        int reorder = 20 + p->pending - p->stock;
        rowf(&out, "%d,%d,%d,%d,%d,%d,%d,%d,%lld\n", sku, p->stock, p->pending, p->stats.shipped,
             p->stats.cancelled, reorder > 0 ? reorder : 0, p->orders.size, p->stats.deliveries,
             p->stats.wait);
    }
    return out;
}

static Output computation(const Data* d) {
    Warehouse w = {0};
    warehouse_replay(&w, d);
    Output out = warehouse_replenishment(&w);
    for (int i = 0; i < 16; i++)
        free(w.products[i].orders.items);
    return out;
}
