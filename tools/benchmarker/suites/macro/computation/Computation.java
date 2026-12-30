import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;

final class Computation {
    record StockEvent(int kind, int sku, int units, int time) {
        static StockEvent read(byte[] feed, int offset) {
            return new StockEvent(feed[offset], feed[offset + 1], feed[offset + 2], offset / 3);
        }
    }

    static final class Purchase {
        final int placed;
        int remaining;

        Purchase(StockEvent order) {
            placed = order.time();
            remaining = order.units();
        }

        int take(int requested) {
            int units = Math.min(requested, remaining);
            remaining -= units;
            return units;
        }
    }

    record Shipment(int units, int age) {}

    static final class DeliveryStats {
        int shipped, cancelled, deliveries;
        long wait;

        void ship(Shipment item) {
            shipped += item.units();
            deliveries++;
            wait += (long) item.units() * item.age();
        }
    }

    static final class Inventory {
        final ArrayDeque<Purchase> orders = new ArrayDeque<>();
        final DeliveryStats stats = new DeliveryStats();
        int stock = 12, pending;

        void consume(int amount, int time, boolean cancel) {
            while (amount > 0 && !orders.isEmpty()) {
                Purchase first = orders.getFirst();
                int units = first.take(amount);
                if (cancel) {
                    stats.cancelled += units;
                } else {
                    stats.ship(new Shipment(units, time - first.placed));
                    stock -= units;
                }
                pending -= units;
                amount -= units;
                if (first.remaining == 0) orders.removeFirst();
            }
        }

        void apply(StockEvent event) {
            switch (event.kind()) {
                case 0 -> stock += event.units();
                case 1 -> {
                    orders.addLast(new Purchase(event));
                    pending += event.units();
                }
                case 2 -> consume(event.units(), event.time(), true);
            }
            consume(stock, event.time(), false);
        }

        void report(StringBuilder out, int sku) {
            int reorder = Math.max(0, 20 + pending - stock);
            out.append(sku).append(',').append(stock).append(',').append(pending).append(',')
                .append(stats.shipped).append(',').append(stats.cancelled).append(',')
                .append(reorder).append(',').append(orders.size()).append(',')
                .append(stats.deliveries).append(',').append(stats.wait).append('\n');
        }
    }

    static final class Warehouse {
        final Inventory[] products = new Inventory[16];

        Warehouse() {
            for (int i = 0; i < products.length; i++) products[i] = new Inventory();
        }

        void replay(byte[] feed) {
            for (int i = 0; i < feed.length; i += 3) {
                StockEvent event = StockEvent.read(feed, i);
                products[event.sku()].apply(event);
            }
        }

        byte[] replenishment() {
            StringBuilder out = new StringBuilder(
                "sku,onhand,pending,shipped,cancelled,reorder,open,deliveries,wait\n");
            for (int i = 0; i < products.length; i++) products[i].report(out, i);
            return out.toString().getBytes(StandardCharsets.US_ASCII);
        }
    }

    static byte[] computation(Data d) {
        Warehouse warehouse = new Warehouse();
        warehouse.replay(d.raw);
        return warehouse.replenishment();
    }
}
