static int64_t quadratic(const Data* d) {
    int32_t total = 0;
    for (auto x : d->A())
        total += (3 * x + 5) * x + 7;
    return total;
}

static int64_t dot(const Data* d) {
    return static_cast<int64_t>(std::inner_product(d->x, d->x + d->n, d->y, 0.0));
}

static int64_t circle(const Data* d) {
    int32_t hits = 0;
    for (int i = 0; i < d->n; i++) {
        auto x = d->a[i], y = d->b[i];
        hits += x * x + y * y <= 100000000;
    }
    return hits;
}

static int64_t covariance(const Data* d) {
    int32_t x = 0, y = 0, xy = 0;
    for (int i = 0; i < d->n; i++) {
        auto a = d->a[i], b = d->b[i];
        x += a;
        y += b;
        xy += a * b;
    }
    return int64_t{d->n} * xy - int64_t{x} * y;
}

static int64_t gcd(const Data* d) {
    int sum = 0;
    for (int i = 0; i < d->n; i++) {
        auto x = d->a[i], y = d->b[i];
        while (y != 0) {
            auto remaining = x % y;
            x = y;
            y = remaining;
        }
        sum += x;
    }
    return sum;
}
