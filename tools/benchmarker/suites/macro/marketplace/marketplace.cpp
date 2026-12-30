namespace market {
enum class Status : uint8_t { Unseen, Paid, Refunded, Declined };
struct Request {
    int id;
    bool refund;
};

struct Order {
    uint8_t buyer, shop, courier, units, price;
    ledger::Transaction settlement(bool refund) const {
        uint8_t escrow = 56 + shop % 8;
        uint8_t total = price * units;
        ledger::Transaction tx{true, {}};
        tx.postings[0] = {buyer, escrow, total};
        tx.postings[1] = {escrow, uint8_t(32 + shop), uint8_t(total - units)};
        tx.postings[2] = {escrow, uint8_t(48 + courier), units};
        if (refund) {
            std::reverse(tx.postings.begin(), tx.postings.end());
            for (auto& leg : tx.postings)
                std::swap(leg.from, leg.to);
        }
        return tx;
    }
};

class OrderBook {
    std::span<const uint8_t> log;

  public:
    std::vector<Status> status;
    explicit OrderBook(std::span<const uint8_t> packets) : log(packets), status(packets.size() / 8) {}
    Request request(size_t index) const {
        auto p = log.subspan(index * 8, 8);
        return {p[1] + 256 * p[2], p[0] == 1};
    }
    Order lookup(int id) const {
        auto p = log.subspan(8 * id, 8);
        return {p[3], p[4], p[5], p[6], p[7]};
    }
};

class CheckoutService {
    ledger::AccountStore accounts;
    OrderBook orders;
    retail::SalesLedger sales;
    std::vector<uint8_t> receipts;

    uint8_t handle(Request r, int day) {
        Status& status = orders.status[r.id];
        if ((!r.refund && status != Status::Unseen) || status == Status::Refunded)
            return 3;
        if (r.refund && status != Status::Paid)
            return 4;
        auto order = orders.lookup(r.id);
        if (!order.settlement(r.refund).apply(accounts)) {
            if (!r.refund)
                status = Status::Declined;
            return 0;
        }
        status = r.refund ? Status::Refunded : Status::Paid;
        sales.post({day, order.shop, int(r.refund), order.units, order.price});
        return r.refund ? 2 : 1;
    }

  public:
    explicit CheckoutService(std::span<const uint8_t> data)
        : accounts(ledger::AccountStore::open(data.first(64))), orders(data.subspan(64)),
          receipts(orders.status.size()) {}
    void run() {
        for (size_t i = 0; i < receipts.size(); ++i)
            receipts[i] = handle(orders.request(i), int(31 * i / receipts.size()));
    }
    Output archiveClose() const {
        auto csv = sales.publish();
        auto balances = accounts.snapshot();
        std::vector<uint8_t> bundle{'M', 'K', 'T', '1'};
        auto word = [&](size_t v) {
            bundle.push_back(uint8_t(v));
            bundle.push_back(uint8_t(v >> 8));
        };
        word(receipts.size());
        word(csv.size());
        bundle.insert(bundle.end(), receipts.begin(), receipts.end());
        bundle.insert(bundle.end(), balances.image.begin(), balances.image.end());
        bundle.insert(bundle.end(), csv.begin(), csv.end());
        bundle.resize((bundle.size() + 1023) / 1024 * 1024, 0);
        return verified_backup(bundle);
    }
};
} // namespace market

static Output marketplace(const Data* d) {
    market::CheckoutService service({d->raw, size_t(d->na)});
    service.run();
    return service.archiveClose();
}
