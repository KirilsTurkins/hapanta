final class Encoding {
    static long decimal(Data d) {
        long sum = 0;
        for (int i = 0; i < d.raw.length; i += 8) {
            int value = 0;
            for (int j = 0; j < 8; j++) value = 10 * value + d.raw[i + j] - '0';
            sum += value;
        }
        return sum;
    }

    static long jsonEscape(Data d) {
        int size = d.raw.length + 2;
        for (byte ch : d.raw) {
            switch (ch) {
                case 8, 9, 10, 12, 13, 34, 92 -> size++;
                default -> { if (ch < 32) size += 5; }
            }
        }
        return size;
    }

    static long runs(Data d) {
        int size = 0;
        for (int i = 0; i < d.n;) {
            int j = i + 1;
            while (j < d.n && d.a[j] == d.a[i]) j++;
            size += 2 * ((j - i + 254) / 255);
            i = j;
        }
        return size;
    }

    static long delta(Data d) {
        int prev = 0, size = d.n;
        for (int x : d.a) {
            int diff = x - prev;
            int z = (diff << 1) ^ (diff >> 31);
            if (z >= 128) size++;
            if (z >= 16384) size++;
            prev = x;
        }
        return size;
    }

    static long utf8Size(Data d) {
        int size = d.n;
        for (int x : d.a) {
            if (x >= 128) size++;
            if (x >= 2048) size++;
            if (x >= 65536) size++;
        }
        return size;
    }
}
