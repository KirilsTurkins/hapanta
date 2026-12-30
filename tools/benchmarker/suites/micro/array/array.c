static int64_t filter_sum(const Data* d) {
    int32_t sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += d->b[i] < 64 ? d->a[i] : 0;
    return sum;
}

static int64_t prefix(const Data* d) {
    int32_t balance = 0, count = 0;
    for (int i = 0; i < d->n; i++) {
        balance += d->a[i];
        count += balance > 0;
    }
    return count;
}

static int64_t group_total(const Data* d) {
    int32_t totals[256] = {0}, best = 0;
    for (int i = 0; i < d->n; i++)
        totals[d->a[i]] += d->b[i];
    for (int k = 0; k < 256; k++)
        if (totals[k] > best)
            best = totals[k];
    return best;
}

static int64_t join_prices(const Data* d) {
    int32_t* price = allocate(d->na, sizeof(*price));
    for (int i = 0; i < d->na; i++)
        price[d->a[i]] = d->b[i];
    int32_t total = 0;
    for (int i = 0; i < d->nc; i++)
        total += price[d->c[i]];
    free(price);
    return total;
}

static int64_t ranges(const Data* d) {
    int32_t* sum = allocate(d->n + 1, sizeof(*sum));
    for (int i = 0; i < d->n; i++)
        sum[i + 1] = sum[i] + d->b[i];
    int64_t total = 0;
    for (int i = 0; i < d->nc; i++) {
        int lo = first_at_least(d->a, d->n, d->c[i]);
        int hi = first_at_least(d->a, d->n, d->c[i] + 128);
        total += sum[hi] - sum[lo];
    }
    free(sum);
    return total;
}

static int64_t rule90(const Data* d) {
    int n = d->n;
    int32_t* cur = allocate(n, sizeof(*cur));
    int32_t* next = allocate(n, sizeof(*next));
    memcpy(cur, d->a, n * sizeof(*cur));
    for (int step = 0; step < 24; step++) {
        next[0] = cur[n - 1] ^ cur[1];
        for (int i = 1; i < n - 1; i++)
            next[i] = cur[i - 1] ^ cur[i + 1];
        next[n - 1] = cur[n - 2] ^ cur[0];
        int32_t* tmp = cur;
        cur = next;
        next = tmp;
    }
    int32_t pop = 0;
    for (int i = 0; i < n; i++)
        pop += cur[i];
    free(cur);
    free(next);
    return pop;
}
