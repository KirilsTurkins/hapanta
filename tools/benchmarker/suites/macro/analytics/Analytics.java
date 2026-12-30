import java.nio.charset.StandardCharsets;

final class Analytics {
    record Invoice(int day, int store, int kind, int units, int cents) {
        long amount() {
            return (long) units * cents;
        }
    }

    static final class OrderFeed {
        private final byte[] input;
        private int offset;

        OrderFeed(byte[] input) {
            this.input = input;
        }

        boolean hasNext() {
            return offset < input.length;
        }

        private int digits(int width) {
            int value = 0;
            for (int i = 0; i < width; i++) value = 10 * value + input[offset++] - '0';
            return value;
        }

        Invoice next() {
            Invoice invoice = new Invoice(digits(2), digits(2), digits(1), digits(2), digits(4));
            offset++;
            return invoice;
        }
    }

    static final class PeriodBook {
        private int sales, returns;
        private long gross, refund;
        private final long[] stores = new long[16];

        void post(Invoice invoice) {
            long amount = invoice.amount();
            switch (invoice.kind()) {
                case 0 -> {
                    sales++;
                    gross += amount;
                    stores[invoice.store()] += amount;
                }
                case 1 -> {
                    returns++;
                    refund += amount;
                    stores[invoice.store()] -= amount;
                }
            }
        }

        void combine(PeriodBook day) {
            sales += day.sales;
            returns += day.returns;
            gross += day.gross;
            refund += day.refund;
            for (int i = 0; i < stores.length; i++) stores[i] += day.stores[i];
        }

        void close(int period, StringBuilder csv) {
            int best = 0;
            long total = 0;
            for (int i = 0; i < stores.length; i++) {
                total += stores[i];
                if (stores[i] > stores[best]) best = i;
            }
            if (total != gross - refund) throw new AssertionError("unbalanced revenue");
            csv.append(period).append(',').append(sales).append(',').append(returns)
                    .append(',').append(gross).append(',').append(refund).append(',').append(best).append('\n');
        }
    }

    static final class SalesLedger {
        private final PeriodBook[] days = new PeriodBook[31];

        SalesLedger() {
            for (int i = 0; i < days.length; i++) days[i] = new PeriodBook();
        }

        void post(Invoice invoice) {
            days[invoice.day()].post(invoice);
        }

        void ingest(OrderFeed feed) {
            while (feed.hasNext()) {
                post(feed.next());
            }
        }

        byte[] publish() {
            PeriodBook month = new PeriodBook();
            StringBuilder csv = new StringBuilder("day,sales,returns,gross,refund,leader\n");
            for (int i = 0; i < days.length; i++) {
                month.combine(days[i]);
                days[i].close(i, csv);
            }
            month.close(31, csv);
            return csv.toString().getBytes(StandardCharsets.US_ASCII);
        }
    }

    static byte[] analytics(Data d) {
        SalesLedger ledger = new SalesLedger();
        ledger.ingest(new OrderFeed(d.raw));
        return ledger.publish();
    }
}
