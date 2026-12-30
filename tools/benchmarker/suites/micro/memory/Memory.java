final class Memory {
    static long stream(Data d) {
        int total = 0;
        for (int x : d.a) total += x;
        return total;
    }

    static long gather(Data d) {
        int total = 0;
        for (int key : d.b) total += d.a[key];
        return total;
    }

    static long walk(Data d) {
        int node = 0;
        for (int i = 0; i < 3 * d.n / 4 + 5; i++) node = d.a[node];
        return node;
    }

    static long scatter(Data d) {
        int[] out = new int[d.n];
        for (int i = 0; i < d.n; i++) out[d.b[i]] = d.a[i];
        int sum = 0;
        for (int i = 0; i < out.length; i++) sum += out[i] * (1 + i % 16);
        return sum;
    }

    static long stride(Data d) {
        int sum = 0;
        for (int i = 0; i < d.n; i++) sum += d.a[(i * 257) % d.n];
        return sum;
    }
}
