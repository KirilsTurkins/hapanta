static int64_t matvec(const Data* d) {
    const int n = d->n;
    double norm = 0;
    for (int i = 0; i < n; i++) {
        double y = 0;
        for (int j = 0; j < n; j++)
            y += d->x[i * n + j] * d->y[j];
        norm += y * y;
    }
    return (int64_t)norm;
}

static int64_t matmul(const Data* d) {
    const int n = d->n;
    double* restrict z = allocate(n * n, sizeof(double));
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < n; k++) {
            double x = d->x[i * n + k];
            for (int j = 0; j < n; j++)
                z[i * n + j] += x * d->y[k * n + j];
        }
    }
    double norm = 0;
    for (int i = 0; i < n * n; i++)
        norm += z[i] * z[i];
    free(z);
    return (int64_t)norm;
}

static int64_t box_blur(const Data* d) {
    int n = d->n, count = 0;
    const int32_t* a = d->a;
    for (int y = 1; y < n - 1; y++) {
        for (int i = y * n + 1; i < (y + 1) * n - 1; i++) {
            int above = a[i - n - 1] + a[i - n] + a[i - n + 1];
            int middle = a[i - 1] + a[i] + a[i + 1];
            int below = a[i + n - 1] + a[i + n] + a[i + n + 1];
            count += above + middle + below >= 1152;
        }
    }
    return count;
}

static int64_t sobel(const Data* d) {
    int n = d->n, count = 0;
    const int32_t* a = d->a;
    for (int y = 1; y < n - 1; y++) {
        for (int i = y * n + 1; i < (y + 1) * n - 1; i++) {
            int gx = a[i - n + 1] - a[i - n - 1] + 2 * (a[i + 1] - a[i - 1]) + a[i + n + 1] - a[i + n - 1];
            int gy = a[i + n - 1] - a[i - n - 1] + 2 * (a[i + n] - a[i - n]) + a[i + n + 1] - a[i - n + 1];
            count += abs(gx) + abs(gy) >= 384;
        }
    }
    return count;
}

static int64_t transpose(const Data* d) {
    int n = d->n, sum = 0;
    int32_t* out = allocate(n * n, sizeof(*out));
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            out[j * n + i] = d->a[i * n + j];
    for (int i = 0; i < n * n; i++)
        sum += out[i] * (1 + i % 16);
    free(out);
    return sum;
}
