static int64_t lower_bound(const Data* d) {
    auto keys = d->A();
    int64_t total = 0;
    for (auto q : d->B())
        total += std::lower_bound(keys.begin(), keys.end(), q) - keys.begin();
    return total;
}

static int64_t sort_keys(const Data* d) {
    std::vector<int32_t> keys(d->a, d->a + d->n);
    std::sort(keys.begin(), keys.end());
    int32_t total = 0;
    for (int i = 0; i < d->n; i++)
        total += keys[i] * (1 + i % 16);
    return total;
}

static int64_t linear_search(const Data* d) {
    auto keys = d->A();
    int sum = 0;
    for (auto q : d->B())
        sum += int(std::find(keys.begin(), keys.end(), q) - keys.begin());
    return sum;
}

static int64_t merge_sorted(const Data* d) {
    auto a = d->A(), b = d->B();
    std::vector<int32_t> merged(a.size() + b.size());
    std::merge(a.begin(), a.end(), b.begin(), b.end(), merged.begin());
    int sum = 0;
    for (int k = 0; k < 2 * d->n; k++)
        sum += merged[k] * (1 + k % 16);
    return sum;
}

static int64_t unique_keys(const Data* d) {
    std::array<bool, 4096> seen{};
    int count = 0;
    for (auto x : d->A()) {
        count += !seen[x];
        seen[x] = true;
    }
    return count;
}

static int64_t inversions(const Data* d) {
    auto a = d->A();
    int count = 0;
    for (int i = 0; i < d->n; i++)
        for (auto x : a.subspan(i + 1))
            count += a[i] > x;
    return count;
}

static int64_t kadane(const Data* d) {
    int sum = 0, best = 0;
    for (auto x : d->A()) {
        sum = std::max(0, sum + x);
        best = std::max(best, sum);
    }
    return best;
}

static int64_t sieve(const Data* d) {
    std::vector<uint8_t> marked(d->n + 1);
    for (int p = 2; p * p <= d->n; p++)
        if (!marked[p])
            for (int j = p * p; j <= d->n; j += p)
                marked[j] = 1;
    return std::count(marked.begin() + 2, marked.end(), 0);
}

static int64_t edit_distance(const Data* d) {
    std::vector<int> row(d->n + 1);
    std::iota(row.begin(), row.end(), 0);
    for (auto x : d->A()) {
        int diagonal = row[0]++;
        for (int j = 1; j <= d->n; j++) {
            int above = row[j];
            row[j] = std::min({above + 1, row[j - 1] + 1, diagonal + (x != d->b[j - 1])});
            diagonal = above;
        }
    }
    return row.back();
}

static int64_t knapsack(const Data* d) {
    std::array<int, 257> best{};
    for (int i = 0; i < d->n; i++)
        for (int j = 256; j >= d->a[i]; j--)
            best[j] = std::max(best[j], best[j - d->a[i]] + d->b[i]);
    return best.back();
}

static int64_t substring(const Data* d) {
    int count = 0;
    for (int i = 0; i <= d->n - 4; i++)
        count += (d->a[i] == d->b[0]) & (d->a[i + 1] == d->b[1]) & (d->a[i + 2] == d->b[2]) &
                 (d->a[i + 3] == d->b[3]);
    return count;
}

static int64_t intervals(const Data* d) {
    int end = 0, total = 0;
    for (int i = 0; i < d->n; i++)
        if (d->a[i] >= end) {
            end = d->b[i];
            total++;
        }
    return total;
}

static int64_t lis(const Data* d) {
    std::vector<int> lens(d->n, 1);
    for (int i = 0; i < d->n; i++)
        for (int j = 0; j < i; j++)
            if (d->a[j] < d->a[i])
                lens[i] = std::max(lens[i], 1 + lens[j]);
    return *std::max_element(lens.begin(), lens.end());
}

static int64_t relax(const Data* d) {
    std::vector<int32_t> cur(d->c, d->c + d->n), next(d->n);
    for (int step = 0; step < 6; step++) {
        for (int v = 0; v < d->n; v++) {
            auto best = cur[v];
            for (int e = 4 * v; e < 4 * v + 4; e++)
                best = std::min(best, d->b[e] + cur[d->a[e]]);
            next[v] = best;
        }
        cur.swap(next);
    }
    return std::accumulate(cur.begin(), cur.end(), int32_t{0});
}
