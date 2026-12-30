final class Array {
    static long filterSum(Data d) {
        int total = 0;
        for (int i = 0; i < d.a.length; i++) {
            if (d.b[i] < 64) total += d.a[i];
        }
        return total;
    }

    static long prefix(Data d) {
        int balance = 0, count = 0;
        for (int x : d.a) {
            balance += x;
            if (balance > 0) count++;
        }
        return count;
    }

    static long groupTotal(Data d) {
        int[] totals = new int[256];
        for (int i = 0; i < d.n; i++) totals[d.a[i]] += d.b[i];
        int best = 0;
        for (int x : totals) best = Math.max(best, x);
        return best;
    }

    static long joinPrices(Data d) {
        int[] prices = new int[d.a.length];
        for (int i = 0; i < d.a.length; i++) prices[d.a[i]] = d.b[i];
        int total = 0;
        for (int key : d.c) total += prices[key];
        return total;
    }

    static long ranges(Data d) {
        int[] sums = new int[d.n + 1];
        for (int i = 0; i < d.n; i++) sums[i + 1] = sums[i] + d.b[i];
        long total = 0;
        for (int lo : d.c) {
            int left = Runner.firstAtLeast(d.a, lo);
            int right = Runner.firstAtLeast(d.a, lo + 128);
            total += sums[right] - sums[left];
        }
        return total;
    }

    static long rule90(Data d) {
        int n = d.n;
        int[] cur = d.a.clone(), next = new int[n];
        for (int step = 0; step < 24; step++) {
            next[0] = cur[n - 1] ^ cur[1];
            for (int i = 1; i < n - 1; i++) next[i] = cur[i - 1] ^ cur[i + 1];
            next[n - 1] = cur[n - 2] ^ cur[0];
            int[] tmp = cur;
            cur = next;
            next = tmp;
        }
        int pop = 0;
        for (int x : cur) pop += x;
        return pop;
    }
}
