static int64_t stream(const Data* d) {
    int32_t sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += d->a[i];
    return sum;
}

static int64_t gather(const Data* d) {
    int32_t sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += d->a[d->b[i]];
    return sum;
}

static int64_t walk(const Data* d) {
    int node = 0;
    for (int i = 0; i < 3 * d->n / 4 + 5; i++)
        node = d->a[node];
    return node;
}

static int64_t scatter(const Data* d) {
    int32_t* out = allocate(d->n, sizeof(*out));
    for (int i = 0; i < d->n; i++)
        out[d->b[i]] = d->a[i];
    int sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += out[i] * (1 + i % 16);
    free(out);
    return sum;
}

static int64_t stride(const Data* d) {
    int sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += d->a[(i * 257) % d->n];
    return sum;
}
