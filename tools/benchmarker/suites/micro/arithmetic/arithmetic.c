static int64_t quadratic(const Data* d) {
    int32_t sum = 0;
    for (int i = 0; i < d->n; i++) {
        int32_t x = d->a[i];
        sum += (3 * x + 5) * x + 7;
    }
    return sum;
}

static int64_t dot(const Data* d) {
    double sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += d->x[i] * d->y[i];
    return (int64_t)sum;
}

static int64_t circle(const Data* d) {
    int32_t hits = 0;
    for (int i = 0; i < d->n; i++) {
        int32_t x = d->a[i], y = d->b[i];
        hits += x * x + y * y <= 100000000;
    }
    return hits;
}

static int64_t covariance(const Data* d) {
    int32_t x = 0, y = 0, xy = 0;
    for (int i = 0; i < d->n; i++) {
        x += d->a[i];
        y += d->b[i];
        xy += d->a[i] * d->b[i];
    }
    return (int64_t)d->n * xy - (int64_t)x * y;
}

static int64_t gcd(const Data* d) {
    int sum = 0;
    for (int i = 0; i < d->n; i++) {
        int a = d->a[i], b = d->b[i];
        while (b) {
            int t = a % b;
            a = b;
            b = t;
        }
        sum += a;
    }
    return sum;
}
