typedef struct {
    const uint8_t* cursor;
    int remaining;
} OrderFeed;
typedef struct {
    int day, store, kind, units, cents;
} Invoice;
typedef struct {
    int sales, returns;
    int64_t gross, refund, stores[16];
} PeriodBook;
typedef struct {
    PeriodBook days[31];
} SalesLedger;

static int invoice_digits(const uint8_t* p, int width) {
    int n = 0;
    for (int i = 0; i < width; i++)
        n = 10 * n + p[i] - '0';
    return n;
}
static Invoice order_feed_next(OrderFeed* feed) {
    const uint8_t* p = feed->cursor;
    feed->cursor += 12;
    feed->remaining--;
    return (Invoice){invoice_digits(p, 2), invoice_digits(p + 2, 2), p[4] - '0', invoice_digits(p + 5, 2),
                     invoice_digits(p + 7, 4)};
}

static void period_post(PeriodBook* book, Invoice row) {
    int64_t amount = (int64_t)row.units * row.cents;
    if (row.kind == 0) {
        book->sales++;
        book->gross += amount;
        book->stores[row.store] += amount;
    } else if (row.kind == 1) {
        book->returns++;
        book->refund += amount;
        book->stores[row.store] -= amount;
    }
}

static void period_combine(PeriodBook* month, const PeriodBook* day) {
    month->sales += day->sales;
    month->returns += day->returns;
    month->gross += day->gross;
    month->refund += day->refund;
    for (int k = 0; k < 16; k++)
        month->stores[k] += day->stores[k];
}

static void period_close(const PeriodBook* period, int id, Output* out) {
    int leader = 0;
    int64_t total = 0;
    for (int k = 0; k < 16; k++) {
        total += period->stores[k];
        if (period->stores[k] > period->stores[leader])
            leader = k;
    }
    if (total != period->gross - period->refund)
        exit(5);
    rowf(out, "%d,%d,%d,%lld,%lld,%d\n", id, period->sales, period->returns, period->gross, period->refund,
         leader);
}

static void sales_post(SalesLedger* ledger, Invoice row) {
    period_post(&ledger->days[row.day], row);
}
static void sales_ingest(SalesLedger* ledger, OrderFeed feed) {
    while (feed.remaining)
        sales_post(ledger, order_feed_next(&feed));
}

static Output sales_publish(const SalesLedger* ledger) {
    Output out = {0};
    rowf(&out, "day,sales,returns,gross,refund,leader\n");
    PeriodBook month = {0};
    for (int day = 0; day < 31; day++) {
        period_combine(&month, &ledger->days[day]);
        period_close(&ledger->days[day], day, &out);
    }
    period_close(&month, 31, &out);
    return out;
}

static Output analytics(const Data* d) {
    SalesLedger ledger = {0};
    sales_ingest(&ledger, (OrderFeed){d->raw, d->n});
    return sales_publish(&ledger);
}
