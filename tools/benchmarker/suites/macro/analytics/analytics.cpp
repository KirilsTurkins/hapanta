namespace retail {
struct Invoice {
    int day, store, kind, units, cents;
    int64_t amount() const {
        return int64_t(units) * cents;
    }
};

class OrderFeed {
    std::string_view input;
    int digits(int width) {
        int value = 0;
        std::from_chars(input.data(), input.data() + width, value);
        input.remove_prefix(width);
        return value;
    }

  public:
    explicit OrderFeed(const Data& d) : input(reinterpret_cast<const char*>(d.raw), d.na) {}
    bool empty() const {
        return input.empty();
    }
    Invoice next() {
        Invoice row{digits(2), digits(2), digits(1), digits(2), digits(4)};
        input.remove_prefix(1);
        return row;
    }
};

class PeriodBook {
    int sales = 0, returns = 0;
    int64_t gross = 0, refund = 0;
    std::array<int64_t, 16> stores{};

  public:
    void post(const Invoice& row) {
        int64_t amount = row.amount();
        if (row.kind == 0) {
            sales++;
            gross += amount;
            stores[row.store] += amount;
        }
        if (row.kind == 1) {
            returns++;
            refund += amount;
            stores[row.store] -= amount;
        }
    }
    void combine(const PeriodBook& day) {
        sales += day.sales;
        returns += day.returns;
        gross += day.gross;
        refund += day.refund;
        for (size_t i = 0; i < stores.size(); i++)
            stores[i] += day.stores[i];
    }
    void close(int period, Output& out) const {
        if (std::accumulate(stores.begin(), stores.end(), int64_t{}) != gross - refund)
            exit(5);
        int best = int(std::max_element(stores.begin(), stores.end()) - stores.begin());
        rowf(&out, "%d,%d,%d,%lld,%lld,%d\n", period, sales, returns, gross, refund, best);
    }
};

class SalesLedger {
    std::array<PeriodBook, 31> days;

  public:
    void post(Invoice order) {
        days[order.day].post(order);
    }
    void ingest(OrderFeed feed) {
        while (!feed.empty())
            post(feed.next());
    }
    Output publish() const {
        Output out = "day,sales,returns,gross,refund,leader\n";
        PeriodBook month;
        for (int i = 0; i < 31; i++) {
            month.combine(days[i]);
            days[i].close(i, out);
        }
        month.close(31, out);
        return out;
    }
};
} // namespace retail

static Output analytics(const Data* d) {
    retail::SalesLedger report;
    report.ingest(retail::OrderFeed(*d));
    return report.publish();
}
