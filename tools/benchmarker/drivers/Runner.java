import java.io.BufferedInputStream;
import java.io.EOFException;
import java.io.IOException;

final class Data {
    final int n;
    final int[] a, b, c;
    final double[] x, y;
    final byte[] raw;

    Data(String mode) throws IOException {
        n = Runner.number();
        int na = Runner.number(), nb = Runner.number(), nc = Runner.number();
        int[] first = vector(na);
        int[] second = vector(nb);
        c = vector(nc);
        boolean fp = mode.equals("double") || mode.equals("rows") || mode.equals("matrix");
        x = fp ? doubles(first) : null;
        y = fp ? doubles(second) : null;
        raw = (mode.equals("bytes") || mode.equals("system")) ? new byte[na] : null;
        if (raw != null) {
            for (int i = 0; i < na; i++) raw[i] = (byte) first[i];
        }
        a = (fp || raw != null) ? null : first;
        b = fp ? null : second;
    }

    private static int[] vector(int n) throws IOException {
        int[] values = new int[n];
        for (int i = 0; i < n; i++) values[i] = Runner.number();
        return values;
    }

    private static double[] doubles(int[] src) {
        double[] values = new double[src.length];
        for (int i = 0; i < src.length; i++) values[i] = src[i];
        return values;
    }
}

public final class Runner {
    private static final BufferedInputStream in = new BufferedInputStream(System.in);
    private static volatile Data input;
    interface Work { long run(Data d); }
    interface Service { byte[] run(Data d); }

    static int number() throws IOException {
        int c;
        do {
            c = in.read();
            if (c < 0) throw new EOFException("incomplete input");
        } while (c <= ' ');
        int sign = 1;
        if (c == '-') {
            sign = -1;
            c = in.read();
        }
        if (c < '0' || c > '9') throw new IOException("invalid integer");
        int x = 0;
        do {
            x = x * 10 + c - '0';
            c = in.read();
        } while (c >= '0' && c <= '9');
        return sign * x;
    }

    static int firstAtLeast(int[] a, int key) {
        int lo = 0, hi = a.length;
        while (lo < hi) {
            int mid = (lo + hi) >>> 1;
            if (a[mid] < key) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    public static void main(String[] args) throws IOException {
        Work work = switch (args[0]) {
            // SUITE_CASES
            default -> null;
        };
        Service service = switch (args[0]) {
            // SYSTEM_CASES
            default -> null;
        };
        input = new Data(args[1]);
        byte[] original = null;
        if (service != null) {
            original = service.run(input);
            StringBuilder output = new StringBuilder("[");
            for (int i = 0; i < original.length; i++) {
                if (i != 0) output.append(' ');
                output.append(original[i] & 255);
            }
            System.out.println(output.append(']'));
        }
        System.out.println(1_000_000_000);
        System.out.flush();

        // Warm-up, calibration and recorded rounds use this exact call site.
        for (int count; (count = number()) != 0;) {
            long ticks = 0, answer = 0;
            for (int i = 0; i < count; i++) {
                long value;
                if (service != null) {
                    long start = System.nanoTime();
                    byte[] body = service.run(input);
                    ticks += System.nanoTime() - start;
                    if (!java.util.Arrays.equals(body, original)) throw new AssertionError("system output changed");
                    value = body.length;
                } else {
                    long start = System.nanoTime();
                    value = work.run(input);
                    ticks += System.nanoTime() - start;
                }
                if (i != 0 && value != answer) throw new AssertionError("unstable result");
                answer = value;
            }
            System.out.println(ticks + " " + answer);
            System.out.flush();
        }
    }
}
