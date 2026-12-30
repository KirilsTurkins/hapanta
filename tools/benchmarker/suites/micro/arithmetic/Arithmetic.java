final class Arithmetic {
    static long quadratic(Data d) {
        int total = 0;
        for (int x : d.a) total += (3 * x + 5) * x + 7;
        return total;
    }

    static long dot(Data d) {
        double sum = 0;
        for (int i = 0; i < d.x.length; i++) sum += d.x[i] * d.y[i];
        return (long) sum;
    }

    static long circle(Data d) {
        int count = 0;
        for (int i = 0; i < d.n; i++) {
            int x = d.a[i], y = d.b[i];
            if (x * x + y * y <= 100000000) count++;
        }
        return count;
    }

    static long covariance(Data d) {
        int x = 0, y = 0, xy = 0;
        for (int i = 0; i < d.n; i++) {
            int a = d.a[i], b = d.b[i];
            x += a;
            y += b;
            xy += a * b;
        }
        return (long) d.n * xy - (long) x * y;
    }

    static long gcd(Data d) {
        int total = 0;
        for (int i = 0; i < d.n; i++) {
            int a = d.a[i], b = d.b[i];
            while (b != 0) {
                int rem = a % b;
                a = b;
                b = rem;
            }
            total += a;
        }
        return total;
    }
}
