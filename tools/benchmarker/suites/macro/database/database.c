typedef struct {
    uint8_t from, to, amount;
} Transfer;
typedef struct {
    uint8_t commit;
    Transfer postings[3];
} Transaction;
typedef struct {
    const uint8_t* next;
    int remaining;
} Journal;
typedef struct {
    uint16_t balances[64];
} AccountStore;
typedef struct {
    uint8_t image[128];
} Checkpoint;
typedef struct {
    AccountStore store;
    Output history;
} RecoveryService;

static Transaction journal_read(Journal* journal) {
    const uint8_t* p = journal->next;
    Transaction tx = {0};
    tx.commit = *p++;
    for (int i = 0; i < 3; i++, p += 3)
        tx.postings[i] = (Transfer){p[0], p[1], p[2]};
    journal->next = p;
    journal->remaining--;
    return tx;
}

static int account_post(AccountStore* store, Transfer t) {
    if (store->balances[t.from] < t.amount)
        return 0;
    store->balances[t.from] -= t.amount;
    store->balances[t.to] += t.amount;
    return 1;
}

static uint8_t transaction_apply(const Transaction* tx, AccountStore* store) {
    AccountStore staged = *store;
    for (int i = 0; i < 3; i++)
        if (!account_post(&staged, tx->postings[i]))
            return 0;
    if (tx->commit)
        *store = staged;
    return tx->commit;
}

static Checkpoint account_snapshot(const AccountStore* store) {
    Checkpoint cp;
    for (int i = 0; i < 64; i++) {
        cp.image[2 * i] = (uint8_t)store->balances[i];
        cp.image[2 * i + 1] = (uint8_t)(store->balances[i] >> 8);
    }
    return cp;
}

static AccountStore checkpoint_recover(const Checkpoint* cp) {
    AccountStore next;
    for (int i = 0; i < 64; i++)
        next.balances[i] = (uint16_t)(cp->image[2 * i] | (cp->image[2 * i + 1] << 8));
    return next;
}

static void recovery_replay(RecoveryService* service, Journal journal) {
    while (journal.remaining) {
        Transaction tx = journal_read(&journal);
        push(&service->history, transaction_apply(&tx, &service->store));
        if (service->history.size % 256 == 0) {
            Checkpoint cp = account_snapshot(&service->store);
            service->store = checkpoint_recover(&cp);
        }
    }
    Checkpoint final = account_snapshot(&service->store);
    append_bytes(&service->history, final.image, sizeof(final.image));
}

static Output database(const Data* d) {
    RecoveryService service = {0};
    for (int i = 0; i < 64; i++)
        service.store.balances[i] = d->raw[i];
    Journal journal = {d->raw + 64, d->n};
    recovery_replay(&service, journal);
    return service.history;
}
