static int64_t matvec(const Data* d) {
    const int n = d->n;
    double norm = 0;
    for (int i = 0; i < n; i++) {
        const auto* row = d->x + i * n;
        auto y = std::inner_product(row, row + n, d->y, 0.0);
        norm += y * y;
    }
    return static_cast<int64_t>(norm);
}

static int64_t matmul(const Data* d) {
    const int n = d->n;
    std::vector<double> z(n * n);
    for (int i = 0; i < n; i++) {
        auto* row = z.data() + i * n;
        for (int k = 0; k < n; k++) {
            const double x = d->x[i * n + k];
            const auto* right = d->y + k * n;
            for (int j = 0; j < n; j++)
                row[j] += x * right[j];
        }
    }
    return static_cast<int64_t>(std::inner_product(z.begin(), z.end(), z.begin(), 0.0));
}

static int64_t box_blur(const Data* d) {
    int n = d->n, count = 0;
    auto rowSum = [](const int32_t* p) { return p[-1] + p[0] + p[1]; };
    for (int y = 1; y < n - 1; y++) {
        for (int x = 1; x < n - 1; x++) {
            const auto* p = d->a + y * n + x;
            count += rowSum(p - n) + rowSum(p) + rowSum(p + n) >= 1152;
        }
    }
    return count;
}

static int64_t sobel(const Data* d) {
    int n = d->n, count = 0;
    for (int y = 1; y < n - 1; y++) {
        for (int x = 1; x < n - 1; x++) {
            const auto* p = d->a + y * n + x;
            auto gx = p[1 - n] - p[-1 - n] + 2 * (p[1] - p[-1]) + p[1 + n] - p[-1 + n];
            auto gy = p[n - 1] - p[-n - 1] + 2 * (p[n] - p[-n]) + p[n + 1] - p[-n + 1];
            count += std::abs(gx) + std::abs(gy) >= 384;
        }
    }
    return count;
}

static int64_t transpose(const Data* d) {
    int n = d->n, sum = 0;
    std::vector<int32_t> out(n * n);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            out[j * n + i] = d->a[i * n + j];
    for (int i = 0; i < n * n; i++)
        sum += out[i] * (1 + i % 16);
    return sum;
}
