import java.nio.ByteBuffer;
import java.nio.ByteOrder;

final class Database {
    record Transfer(int from, int to, int amount) {
        static Transfer read(ByteBuffer input) {
            return new Transfer(input.get() & 255, input.get() & 255, input.get() & 255);
        }
    }

    record Transaction(boolean commit, Transfer first, Transfer second, Transfer third) {
        static Transaction read(ByteBuffer log) {
            return new Transaction(log.get() != 0, Transfer.read(log), Transfer.read(log), Transfer.read(log));
        }

        boolean apply(AccountStore store) {
            store.begin();
            if (!store.post(first) || !store.post(second) || !store.post(third) || !commit) return false;
            store.commit();
            return true;
        }
    }

    static final class AccountStore {
        private int[] balances = new int[64];
        private int[] staged = new int[64];

        static AccountStore open(ByteBuffer input) {
            AccountStore store = new AccountStore();
            for (int i = 0; i < 64; i++) store.balances[i] = input.get() & 255;
            return store;
        }

        void begin() {
            System.arraycopy(balances, 0, staged, 0, balances.length);
        }

        boolean post(Transfer t) {
            if (staged[t.from()] < t.amount()) return false;
            staged[t.from()] -= t.amount();
            staged[t.to()] += t.amount();
            return true;
        }

        void commit() {
            int[] prior = balances;
            balances = staged;
            staged = prior;
        }

        Checkpoint snapshot() {
            ByteBuffer image = ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN);
            for (int amount : balances) image.putShort((short) amount);
            return new Checkpoint(image.array());
        }
    }

    record Checkpoint(byte[] image) {
        AccountStore recover() {
            ByteBuffer data = ByteBuffer.wrap(image).order(ByteOrder.LITTLE_ENDIAN);
            AccountStore next = new AccountStore();
            for (int i = 0; i < 64; i++) next.balances[i] = data.getShort() & 65535;
            return next;
        }
    }

    static final class RecoveryService {
        byte[] replay(ByteBuffer log) {
            AccountStore accounts = AccountStore.open(log);
            int count = log.remaining() / 10;
            byte[] history = new byte[count + 128];
            for (int i = 0; i < count; i++) {
                Transaction tx = Transaction.read(log);
                history[i] = (byte) (tx.apply(accounts) ? 1 : 0);
                if ((i + 1) % 256 == 0) accounts = accounts.snapshot().recover();
            }
            System.arraycopy(accounts.snapshot().image(), 0, history, count, 128);
            return history;
        }
    }

    static byte[] database(Data d) {
        return new RecoveryService().replay(ByteBuffer.wrap(d.raw));
    }
}
