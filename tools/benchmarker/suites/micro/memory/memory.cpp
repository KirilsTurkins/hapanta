static int64_t stream(const Data* d) {
    return std::accumulate(d->a, d->a + d->n, int32_t{0});
}

static int64_t gather(const Data* d) {
    int32_t total = 0;
    for (auto i : d->B())
        total += d->a[i];
    return total;
}

static int64_t walk(const Data* d) {
    int node = 0;
    for (int i = 0; i < 3 * d->n / 4 + 5; i++)
        node = d->a[node];
    return node;
}

static int64_t scatter(const Data* d) {
    std::vector<int32_t> out(d->n);
    for (int i = 0; i < d->n; i++)
        out[d->b[i]] = d->a[i];
    int sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += out[i] * (1 + i % 16);
    return sum;
}

static int64_t stride(const Data* d) {
    int sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += d->a[(i * 257) % d->n];
    return sum;
}
