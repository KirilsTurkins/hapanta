namespace ledger {
struct Transfer {
    uint8_t from, to, amount;
};
struct Checkpoint;
class AccountStore {
    std::array<uint16_t, 64> balances{};
    friend struct Checkpoint;

  public:
    static AccountStore open(std::span<const uint8_t> data) {
        AccountStore store;
        std::copy_n(data.begin(), 64, store.balances.begin());
        return store;
    }
    bool post(Transfer t) {
        if (balances[t.from] < t.amount)
            return false;
        balances[t.from] -= t.amount;
        balances[t.to] += t.amount;
        return true;
    }
    Checkpoint snapshot() const;
};

struct Checkpoint {
    std::array<uint8_t, 128> image{};
    AccountStore recover() const {
        AccountStore store;
        for (size_t i = 0; i < 64; i++)
            store.balances[i] = uint16_t(image[2 * i] | (image[2 * i + 1] << 8));
        return store;
    }
};

Checkpoint AccountStore::snapshot() const {
    Checkpoint cp;
    for (size_t i = 0; i < balances.size(); i++) {
        cp.image[2 * i] = uint8_t(balances[i]);
        cp.image[2 * i + 1] = uint8_t(balances[i] >> 8);
    }
    return cp;
}

struct Transaction {
    bool commit;
    std::array<Transfer, 3> postings;
    bool apply(AccountStore& accounts) const {
        auto staged = accounts;
        for (auto transfer : postings)
            if (!staged.post(transfer))
                return false;
        if (commit)
            accounts = staged;
        return commit;
    }
};

class Journal {
    std::span<const uint8_t> bytes;

  public:
    explicit Journal(std::span<const uint8_t> input) : bytes(input) {}
    bool empty() const {
        return bytes.empty();
    }
    Transaction next() {
        Transaction tx{bytes[0] != 0, {}};
        for (size_t i = 0; i < tx.postings.size(); i++) {
            size_t p = 1 + 3 * i;
            tx.postings[i] = {bytes[p], bytes[p + 1], bytes[p + 2]};
        }
        bytes = bytes.subspan(10);
        return tx;
    }
};

class RecoveryService {
    AccountStore accounts;

  public:
    explicit RecoveryService(AccountStore start) : accounts(start) {}
    Output replay(Journal log) {
        Output history;
        while (!log.empty()) {
            history.push_back(char(log.next().apply(accounts)));
            if (history.size() % 256 == 0)
                accounts = accounts.snapshot().recover();
        }
        auto final = accounts.snapshot();
        append_bytes(&history, final.image.data(), 128);
        return history;
    }
};
} // namespace ledger

static Output database(const Data* d) {
    std::span input(d->raw, d->na);
    ledger::RecoveryService service(ledger::AccountStore::open(input.first(64)));
    return service.replay(ledger::Journal(input.subspan(64)));
}
