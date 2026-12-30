final class Algorithms {
    static long lowerBound(Data d) {
        long total = 0;
        for (int q : d.b) total += Runner.firstAtLeast(d.a, q);
        return total;
    }

    static long sortKeys(Data d) {
        int[] keys = d.a.clone();
        java.util.Arrays.sort(keys);
        int total = 0;
        for (int i = 0; i < keys.length; i++) total += keys[i] * (1 + i % 16);
        return total;
    }

    static long linearSearch(Data d) {
        int sum = 0;
        for (int q : d.b) {
            int i = 0;
            while (i < d.n && d.a[i] != q) i++;
            sum += i;
        }
        return sum;
    }

    static long mergeSorted(Data d) {
        int[] merged = new int[d.n * 2];
        int i = 0, j = 0, sum = 0;
        for (int k = 0; k < merged.length; k++) {
            boolean left = j == d.n || (i < d.n && d.a[i] <= d.b[j]);
            merged[k] = left ? d.a[i++] : d.b[j++];
        }
        for (int k = 0; k < merged.length; k++) sum += merged[k] * (1 + k % 16);
        return sum;
    }

    static long uniqueKeys(Data d) {
        boolean[] seen = new boolean[4096];
        int count = 0;
        for (int x : d.a) {
            if (!seen[x]) count++;
            seen[x] = true;
        }
        return count;
    }

    static long inversions(Data d) {
        int count = 0;
        for (int i = 0; i < d.n; i++) {
            for (int j = i + 1; j < d.n; j++) count += d.a[i] > d.a[j] ? 1 : 0;
        }
        return count;
    }

    static long kadane(Data d) {
        int sum = 0, best = 0;
        for (int x : d.a) {
            sum = Math.max(0, sum + x);
            best = Math.max(best, sum);
        }
        return best;
    }

    static long sieve(Data d) {
        boolean[] marked = new boolean[d.n + 1];
        for (int p = 2; p * p <= d.n; p++) {
            if (!marked[p]) {
                for (int j = p * p; j <= d.n; j += p) marked[j] = true;
            }
        }
        int count = 0;
        for (int i = 2; i <= d.n; i++) if (!marked[i]) count++;
        return count;
    }

    static long editDistance(Data d) {
        int[] row = new int[d.n + 1];
        for (int j = 0; j <= d.n; j++) row[j] = j;
        for (int x : d.a) {
            int diagonal = row[0]++;
            for (int j = 1; j <= d.n; j++) {
                int above = row[j], cost = diagonal + (x == d.b[j - 1] ? 0 : 1);
                row[j] = Math.min(cost, 1 + Math.min(row[j - 1], above));
                diagonal = above;
            }
        }
        return row[d.n];
    }

    static long knapsack(Data d) {
        int[] best = new int[257];
        for (int i = 0; i < d.n; i++) {
            for (int j = 256; j >= d.a[i]; j--) {
                best[j] = Math.max(best[j], best[j - d.a[i]] + d.b[i]);
            }
        }
        return best[256];
    }

    static long substring(Data d) {
        int count = 0;
        for (int i = 0; i <= d.n - 4; i++) {
            if ((d.a[i] == d.b[0]) & (d.a[i + 1] == d.b[1])
                    & (d.a[i + 2] == d.b[2]) & (d.a[i + 3] == d.b[3])) count++;
        }
        return count;
    }

    static long intervals(Data d) {
        int end = 0, total = 0;
        for (int i = 0; i < d.n; i++) {
            if (d.a[i] >= end) {
                end = d.b[i];
                total++;
            }
        }
        return total;
    }

    static long lis(Data d) {
        int[] lengths = new int[d.n];
        int best = 0;
        for (int i = 0; i < d.n; i++) {
            int length = 1;
            for (int j = 0; j < i; j++) {
                if (d.a[j] < d.a[i]) length = Math.max(length, lengths[j] + 1);
            }
            lengths[i] = length;
            best = Math.max(best, length);
        }
        return best;
    }

    static long relax(Data d) {
        int[] cur = d.c.clone(), next = new int[d.n];
        for (int step = 0; step < 6; step++) {
            for (int v = 0; v < d.n; v++) {
                int best = cur[v];
                for (int e = 4 * v; e < 4 * v + 4; e++) {
                    best = Math.min(best, d.b[e] + cur[d.a[e]]);
                }
                next[v] = best;
            }
            int[] tmp = cur;
            cur = next;
            next = tmp;
        }
        int total = 0;
        for (int cost : cur) total += cost;
        return total;
    }
}
