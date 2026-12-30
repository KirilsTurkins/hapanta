static int64_t decimal(const Data* d) {
    int64_t total = 0;
    for (int i = 0; i < d->na; i += 8) {
        int32_t value = 0;
        for (int j = 0; j < 8; j++)
            value = 10 * value + d->raw[i + j] - '0';
        total += value;
    }
    return total;
}

static int64_t json_escape(const Data* d) {
    int size = d->na + 2;
    for (int i = 0; i < d->na; i++) {
        int ch = d->raw[i];
        if (ch == 34 || ch == 92 || ch == 8 || ch == 9 || ch == 10 || ch == 12 || ch == 13)
            size++;
        else if (ch < 32)
            size += 5;
    }
    return size;
}

static int64_t runs(const Data* d) {
    int size = 0;
    for (int start = 0; start < d->n;) {
        int end = start + 1;
        while (end < d->n && d->a[end] == d->a[start])
            end++;
        size += 2 * ((end - start + 254) / 255);
        start = end;
    }
    return size;
}

static int64_t delta(const Data* d) {
    int32_t prev = 0, size = d->n;
    for (int i = 0; i < d->n; i++) {
        int32_t diff = d->a[i] - prev;
        int32_t z = diff >= 0 ? 2 * diff : -2 * diff - 1;
        size += (z >= 128) + (z >= 16384);
        prev = d->a[i];
    }
    return size;
}

static int64_t utf8_size(const Data* d) {
    int count = d->n;
    for (int i = 0; i < d->n; i++) {
        int x = d->a[i];
        count += (x >= 128) + (x >= 2048) + (x >= 65536);
    }
    return count;
}
