import java.nio.ByteBuffer;
import java.nio.ByteOrder;

final class Marketplace {
    enum Status { UNSEEN, PAID, REFUNDED, DECLINED }
    record Request(int id, boolean refund) {}

    record Order(int buyer, int shop, int courier, int units, int price) {
        Database.Transaction settlement(boolean refund) {
            int escrow = 56 + shop % 8;
            int total = price * units;
            var debit = new Database.Transfer(buyer, escrow, total);
            var proceeds = new Database.Transfer(escrow, 32 + shop, total - units);
            var fee = new Database.Transfer(escrow, 48 + courier, units);
            if (refund) return new Database.Transaction(true, reverse(fee), reverse(proceeds), reverse(debit));
            return new Database.Transaction(true, debit, proceeds, fee);
        }

        private Database.Transfer reverse(Database.Transfer leg) {
            return new Database.Transfer(leg.to(), leg.from(), leg.amount());
        }
    }

    record OrderBook(ByteBuffer log, Status[] status) {
        static OrderBook open(ByteBuffer input) {
            int count = input.remaining() / 8;
            Status[] states = new Status[count];
            java.util.Arrays.fill(states, Status.UNSEEN);
            return new OrderBook(input.slice().order(ByteOrder.LITTLE_ENDIAN), states);
        }

        Request request(int index) {
            int p = 8 * index;
            return new Request(log.getShort(p + 1) & 65535, log.get(p) == 1);
        }

        Order lookup(int id) {
            int p = 8 * id;
            return new Order(log.get(p + 3), log.get(p + 4), log.get(p + 5), log.get(p + 6), log.get(p + 7));
        }
    }

    static final class CheckoutService {
        final Database.AccountStore accounts;
        final OrderBook orders;
        final Analytics.SalesLedger sales = new Analytics.SalesLedger();
        final byte[] receipts;

        CheckoutService(ByteBuffer input) {
            accounts = Database.AccountStore.open(input);
            orders = OrderBook.open(input);
            receipts = new byte[orders.status().length];
        }

        byte handle(Request r, int day) {
            Status status = orders.status()[r.id()];
            if ((!r.refund() && status != Status.UNSEEN) || status == Status.REFUNDED) return 3;
            if (r.refund() && status != Status.PAID) return 4;
            Order order = orders.lookup(r.id());
            if (!order.settlement(r.refund()).apply(accounts)) {
                if (!r.refund()) orders.status()[r.id()] = Status.DECLINED;
                return 0;
            }
            orders.status()[r.id()] = r.refund() ? Status.REFUNDED : Status.PAID;
            int kind = r.refund() ? 1 : 0;
            sales.post(new Analytics.Invoice(day, order.shop(), kind, order.units(), order.price()));
            return (byte) (kind + 1);
        }

        void run() {
            for (int i = 0; i < receipts.length; i++) {
                receipts[i] = handle(orders.request(i), 31 * i / receipts.length);
            }
        }

        byte[] archiveClose() {
            byte[] csv = sales.publish();
            byte[] balances = accounts.snapshot().image();
            int size = 8 + receipts.length + balances.length + csv.length;
            ByteBuffer bundle = ByteBuffer.allocate((size + 1023) / 1024 * 1024);
            bundle.putInt(0x4D4B5431).order(ByteOrder.LITTLE_ENDIAN);
            bundle.putShort((short) receipts.length).putShort((short) csv.length);
            bundle.put(receipts).put(balances).put(csv);
            return Compression.verifiedBackup(bundle.array());
        }
    }

    static byte[] marketplace(Data d) {
        CheckoutService checkout = new CheckoutService(ByteBuffer.wrap(d.raw));
        checkout.run();
        return checkout.archiveClose();
    }
}
