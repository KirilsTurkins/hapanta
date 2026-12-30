static int64_t filter_sum(const Data* d) {
    int32_t sum = 0;
    for (int i = 0; i < d->n; i++)
        if (d->b[i] < 64)
            sum += d->a[i];
    return sum;
}

static int64_t prefix(const Data* d) {
    int32_t balance = 0, count = 0;
    for (auto x : d->A()) {
        balance += x;
        count += balance > 0;
    }
    return count;
}

static int64_t group_total(const Data* d) {
    std::array<int32_t, 256> totals{};
    for (int i = 0; i < d->n; i++)
        totals[d->a[i]] += d->b[i];
    return *std::max_element(totals.begin(), totals.end());
}

static int64_t join_prices(const Data* d) {
    std::vector<int32_t> price(d->na);
    for (int i = 0; i < d->na; i++)
        price[d->a[i]] = d->b[i];
    int32_t sum = 0;
    for (auto key : d->C())
        sum += price[key];
    return sum;
}

static int64_t ranges(const Data* d) {
    std::vector<int32_t> sums(d->n + 1);
    std::partial_sum(d->b, d->b + d->n, sums.begin() + 1);
    auto find = [&](auto t) { return std::lower_bound(d->a, d->a + d->n, t) - d->a; };
    int64_t total = 0;
    for (auto lo : d->C())
        total += sums[find(lo + 128)] - sums[find(lo)];
    return total;
}

static int64_t rule90(const Data* d) {
    int n = d->n;
    std::vector<int32_t> cur(d->a, d->a + n), next(n);
    for (int step = 0; step < 24; step++) {
        next.front() = cur.back() ^ cur[1];
        for (int i = 1; i < n - 1; i++)
            next[i] = cur[i - 1] ^ cur[i + 1];
        next.back() = cur[n - 2] ^ cur.front();
        cur.swap(next);
    }
    return std::accumulate(cur.begin(), cur.end(), int32_t{0});
}
