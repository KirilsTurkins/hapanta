static int64_t decimal(const Data* d) {
    int64_t total = 0;
    for (int i = 0; i < d->na; i += 8) {
        int32_t value = 0;
        for (auto ch : std::span(d->raw + i, 8))
            value = 10 * value + ch - '0';
        total += value;
    }
    return total;
}

static int64_t json_escape(const Data* d) {
    int size = d->na + 2;
    for (auto ch : std::span(d->raw, d->na)) {
        switch (ch) {
        case 8:
        case 9:
        case 10:
        case 12:
        case 13:
        case 34:
        case 92:
            size++;
            break;
        default:
            if (ch < 32)
                size += 5;
        }
    }
    return size;
}

static int64_t runs(const Data* d) {
    auto data = d->A();
    int64_t size = 0;
    for (auto pos = data.begin(); pos != data.end();) {
        auto end = std::find_if(pos, data.end(), [key = *pos](auto x) { return x != key; });
        size += 2 * ((end - pos + 254) / 255);
        pos = end;
    }
    return size;
}

static int64_t delta(const Data* d) {
    int32_t prev = 0, size = d->n;
    for (auto x : d->A()) {
        auto diff = x - prev;
        auto z = diff >= 0 ? 2 * diff : -2 * diff - 1;
        size += (z >= 128) + (z >= 16384);
        prev = x;
    }
    return size;
}

static int64_t utf8_size(const Data* d) {
    int count = d->n;
    for (auto x : d->A())
        count += (x >= 128) + (x >= 2048) + (x >= 65536);
    return count;
}
