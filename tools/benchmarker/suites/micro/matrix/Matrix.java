final class Matrix {
    static long matvec(Data d) {
        int n = d.n;
        double norm = 0;
        for (int i = 0; i < n; i++) {
            double y = 0;
            for (int j = 0; j < n; j++) y += d.x[i * n + j] * d.y[j];
            norm += y * y;
        }
        return (long) norm;
    }

    static long matmul(Data d) {
        int n = d.n;
        double[] z = new double[n * n];
        for (int i = 0; i < n; i++) {
            for (int k = 0; k < n; k++) {
                double x = d.x[i * n + k];
                for (int j = 0; j < n; j++) z[i * n + j] += x * d.y[k * n + j];
            }
        }
        double norm = 0;
        for (double cell : z) norm += cell * cell;
        return (long) norm;
    }

    static long boxBlur(Data d) {
        int[] a = d.a;
        int n = d.n, count = 0;
        for (int y = 1; y < n - 1; y++) {
            for (int i = y * n + 1; i < (y + 1) * n - 1; i++) {
                int above = a[i - n - 1] + a[i - n] + a[i - n + 1];
                int middle = a[i - 1] + a[i] + a[i + 1];
                int below = a[i + n - 1] + a[i + n] + a[i + n + 1];
                if (above + middle + below >= 1152) count++;
            }
        }
        return count;
    }

    static long sobel(Data d) {
        int[] a = d.a;
        int n = d.n, count = 0;
        for (int y = 1; y < n - 1; y++) {
            for (int i = y * n + 1; i < (y + 1) * n - 1; i++) {
                int gx = a[i - n + 1] - a[i - n - 1] + 2 * (a[i + 1] - a[i - 1])
                       + a[i + n + 1] - a[i + n - 1];
                int gy = a[i + n - 1] - a[i - n - 1] + 2 * (a[i + n] - a[i - n])
                       + a[i + n + 1] - a[i - n + 1];
                if (Math.abs(gx) + Math.abs(gy) >= 384) count++;
            }
        }
        return count;
    }

    static long transpose(Data d) {
        int[] out = new int[d.a.length];
        for (int i = 0; i < d.n; i++) {
            for (int j = 0; j < d.n; j++) out[j * d.n + i] = d.a[i * d.n + j];
        }
        int sum = 0;
        for (int i = 0; i < out.length; i++) sum += out[i] * (1 + i % 16);
        return sum;
    }
}
