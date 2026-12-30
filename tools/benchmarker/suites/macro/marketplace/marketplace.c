enum MarketStatus { ORDER_UNSEEN, ORDER_PAID, ORDER_REFUNDED, ORDER_DECLINED };
typedef struct {
    int id, refund;
} MarketRequest;
typedef struct {
    uint8_t buyer, shop, courier, units, price;
} MarketOrder;
typedef struct {
    const uint8_t* log;
    uint8_t* status;
    int count;
} OrderBook;
typedef struct {
    AccountStore accounts;
    OrderBook orders;
    SalesLedger sales;
    uint8_t* receipts;
} CheckoutService;

static MarketRequest market_request(const OrderBook* book, int index) {
    const uint8_t* p = book->log + index * 8;
    MarketRequest request = {p[1] + 256 * p[2], p[0] == 1};
    return request;
}

static MarketOrder market_lookup(const OrderBook* book, int id) {
    const uint8_t* p = book->log + id * 8;
    MarketOrder order = {p[3], p[4], p[5], p[6], p[7]};
    return order;
}

static Transaction market_settlement(MarketOrder order, int refund) {
    uint8_t escrow = 56 + order.shop % 8;
    uint8_t total = order.price * order.units;
    Transaction tx = {1,
                      {{order.buyer, escrow, total},
                       {escrow, 32 + order.shop, total - order.units},
                       {escrow, 48 + order.courier, order.units}}};
    if (refund) {
        Transfer first = tx.postings[0];
        tx.postings[0] = tx.postings[2];
        tx.postings[2] = first;
        for (int i = 0; i < 3; i++) {
            Transfer* leg = &tx.postings[i];
            uint8_t from = leg->from;
            leg->from = leg->to;
            leg->to = from;
        }
    }
    return tx;
}

static uint8_t checkout_handle(CheckoutService* service, MarketRequest r, int day) {
    uint8_t* status = service->orders.status + r.id;
    if ((!r.refund && *status != ORDER_UNSEEN) || *status == ORDER_REFUNDED)
        return 3;
    if (r.refund && *status != ORDER_PAID)
        return 4;
    MarketOrder order = market_lookup(&service->orders, r.id);
    Transaction tx = market_settlement(order, r.refund);
    if (!transaction_apply(&tx, &service->accounts)) {
        if (!r.refund)
            *status = ORDER_DECLINED;
        return 0;
    }
    *status = r.refund ? ORDER_REFUNDED : ORDER_PAID;
    Invoice sale = {day, order.shop, r.refund, order.units, order.price};
    sales_post(&service->sales, sale);
    return r.refund ? 2 : 1;
}

static void checkout_run(CheckoutService* service, const Data* d) {
    for (int i = 0; i < 64; i++)
        service->accounts.balances[i] = d->raw[i];
    service->orders = (OrderBook){d->raw + 64, allocate(d->n, 1), d->n};
    service->receipts = allocate(d->n, 1);
    for (int i = 0; i < d->n; i++) {
        MarketRequest r = market_request(&service->orders, i);
        service->receipts[i] = checkout_handle(service, r, 31 * i / d->n);
    }
}

static Output checkout_archive(const CheckoutService* service) {
    int n = service->orders.count;
    Output csv = sales_publish(&service->sales);
    Checkpoint cp = account_snapshot(&service->accounts);
    int size = ((8 + n + 128 + csv.size + 1023) / 1024) * 1024;
    uint8_t* bundle = allocate(size, 1);
    memcpy(bundle, "MKT1", 4);
    bundle[4] = (uint8_t)n;
    bundle[5] = (uint8_t)(n >> 8);
    bundle[6] = (uint8_t)csv.size;
    bundle[7] = (uint8_t)(csv.size >> 8);
    memcpy(bundle + 8, service->receipts, n);
    memcpy(bundle + 8 + n, cp.image, 128);
    memcpy(bundle + 8 + n + 128, csv.bytes, csv.size);
    Output archive = verified_backup(bundle, size);
    free(bundle);
    dispose(&csv);
    return archive;
}

static Output marketplace(const Data* d) {
    CheckoutService service = {0};
    checkout_run(&service, d);
    Output result = checkout_archive(&service);
    free(service.orders.status);
    free(service.receipts);
    return result;
}
