static int64_t lower_bound(const Data* d) {
    int64_t total = 0;
    for (int i = 0; i < d->nb; i++)
        total += first_at_least(d->a, d->n, d->b[i]);
    return total;
}

static int compare_keys(const void* a, const void* b) {
    int32_t x = *(const int32_t*)a, y = *(const int32_t*)b;
    return (x > y) - (x < y);
}

static int64_t sort_keys(const Data* d) {
    int32_t* keys = allocate(d->n, sizeof(*keys));
    memcpy(keys, d->a, d->n * sizeof(*keys));
    qsort(keys, d->n, sizeof(*keys), compare_keys);
    int32_t sum = 0;
    for (int i = 0; i < d->n; i++)
        sum += keys[i] * (1 + i % 16);
    free(keys);
    return sum;
}

static int64_t linear_search(const Data* d) {
    int sum = 0;
    for (int k = 0; k < d->nb; k++) {
        int i = 0;
        while (i < d->n && d->a[i] != d->b[k])
            i++;
        sum += i;
    }
    return sum;
}

static int64_t merge_sorted(const Data* d) {
    int n = d->n, i = 0, j = 0;
    int32_t* merged = allocate(2 * n, sizeof(*merged));
    for (int k = 0; k < 2 * n; k++)
        merged[k] = j == n || (i < n && d->a[i] <= d->b[j]) ? d->a[i++] : d->b[j++];
    int sum = 0;
    for (int k = 0; k < 2 * n; k++)
        sum += merged[k] * (1 + k % 16);
    free(merged);
    return sum;
}

static int64_t unique_keys(const Data* d) {
    unsigned char seen[4096] = {0};
    int count = 0;
    for (int i = 0; i < d->n; i++) {
        int x = d->a[i];
        count += !seen[x];
        seen[x] = 1;
    }
    return count;
}

static int64_t inversions(const Data* d) {
    int count = 0;
    for (int i = 0; i < d->n; i++)
        for (int j = i + 1; j < d->n; j++)
            count += d->a[i] > d->a[j];
    return count;
}

static int64_t kadane(const Data* d) {
    int sum = 0, best = 0;
    for (int i = 0; i < d->n; i++) {
        sum += d->a[i];
        if (sum < 0)
            sum = 0;
        if (best < sum)
            best = sum;
    }
    return best;
}

static int64_t sieve(const Data* d) {
    int n = d->n, count = 0;
    unsigned char* marked = allocate(n + 1, 1);
    for (int p = 2; p * p <= n; p++)
        if (!marked[p])
            for (int j = p * p; j <= n; j += p)
                marked[j] = 1;
    for (int i = 2; i <= n; i++)
        count += !marked[i];
    free(marked);
    return count;
}

static int64_t edit_distance(const Data* d) {
    int n = d->n;
    int* row = allocate(n + 1, sizeof(*row));
    for (int j = 0; j <= n; j++)
        row[j] = j;
    for (int i = 1; i <= n; i++) {
        int diagonal = row[0];
        row[0] = i;
        for (int j = 1; j <= n; j++) {
            int above = row[j], cost = diagonal + (d->a[i - 1] != d->b[j - 1]);
            if (cost > above + 1)
                cost = above + 1;
            if (cost > row[j - 1] + 1)
                cost = row[j - 1] + 1;
            row[j] = cost;
            diagonal = above;
        }
    }
    int answer = row[n];
    free(row);
    return answer;
}

static int64_t knapsack(const Data* d) {
    int best[257] = {0};
    for (int i = 0; i < d->n; i++)
        for (int j = 256; j >= d->a[i]; j--) {
            int take = best[j - d->a[i]] + d->b[i];
            if (best[j] < take)
                best[j] = take;
        }
    return best[256];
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
    int* lens = allocate(d->n, sizeof(*lens));
    int best = 0;
    for (int i = 0; i < d->n; i++) {
        int len = 1;
        for (int j = 0; j < i; j++)
            if (d->a[j] < d->a[i] && lens[j] >= len)
                len = lens[j] + 1;
        lens[i] = len;
        if (len > best)
            best = len;
    }
    free(lens);
    return best;
}

static int64_t relax(const Data* d) {
    int32_t* cur = allocate(d->n, sizeof(*cur));
    int32_t* next = allocate(d->n, sizeof(*next));
    memcpy(cur, d->c, d->n * sizeof(*cur));
    for (int step = 0; step < 6; step++) {
        for (int v = 0; v < d->n; v++) {
            int32_t best = cur[v];
            for (int e = 4 * v; e < 4 * v + 4; e++) {
                int32_t cost = cur[d->a[e]] + d->b[e];
                if (cost < best)
                    best = cost;
            }
            next[v] = best;
        }
        int32_t* tmp = cur;
        cur = next;
        next = tmp;
    }
    int32_t total = 0;
    for (int v = 0; v < d->n; v++)
        total += cur[v];
    free(cur);
    free(next);
    return total;
}
