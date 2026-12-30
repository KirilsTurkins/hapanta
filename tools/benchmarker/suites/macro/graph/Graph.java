import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.Arrays;

final class Graph {
    record Request(int from, int to, int closed) {
        static Request read(ByteBuffer input) {
            return new Request(input.getChar(), input.getChar(), input.getChar());
        }

        int slot() {
            return (31 * from + 7 * to + closed) % 64;
        }
    }

    record Network(int[][] links) {
        static Network load(ByteBuffer input) {
            int[][] rows = new int[input.getChar()][4];
            for (int[] row : rows) {
                for (int i = 0; i < row.length; i++) row[i] = input.getChar();
            }
            return new Network(rows);
        }
    }

    static final class Planner {
        private final Network network;
        private final int[] parent, queue;

        Planner(Network network) {
            this.network = network;
            parent = new int[network.links().length];
            queue = new int[parent.length];
        }

        int[] route(Request q) {
            if (q.from() == q.closed() || q.to() == q.closed()) return new int[0];
            Arrays.fill(parent, -1);
            int head = 0, tail = 0;
            queue[tail++] = q.from();
            parent[q.from()] = q.from();
            while (head < tail) {
                int v = queue[head++];
                if (v == q.to()) return trace(v);
                for (int next : network.links()[v]) {
                    if (next == q.closed() || parent[next] != -1) continue;
                    parent[next] = v;
                    queue[tail++] = next;
                }
            }
            return new int[0];
        }

        private int[] trace(int v) {
            int i = queue.length;
            for (;;) {
                queue[--i] = v;
                if (parent[v] == v) return Arrays.copyOfRange(queue, i, queue.length);
                v = parent[v];
            }
        }
    }

    record Itinerary(Request request, byte[] encoded) {
        static Itinerary create(Request q, int[] path) {
            ByteBuffer out = ByteBuffer.allocate(8 + 2 * path.length).order(ByteOrder.LITTLE_ENDIAN);
            out.putShort((short) q.from()).putShort((short) q.to()).putShort((short) q.closed());
            out.putShort((short) path.length);
            for (int station : path) out.putShort((short) station);
            return new Itinerary(q, out.array());
        }
    }

    static final class JourneyService {
        private final Planner planner;
        private final Itinerary[] cache = new Itinerary[64];

        JourneyService(Network map) {
            planner = new Planner(map);
        }

        Itinerary serve(Request request) {
            int slot = request.slot();
            Itinerary hit = cache[slot];
            if (hit != null && hit.request().equals(request)) return hit;
            Itinerary trip = Itinerary.create(request, planner.route(request));
            cache[slot] = trip;
            return trip;
        }
    }

    static byte[] graph(Data d) {
        ByteBuffer input = ByteBuffer.wrap(d.raw).order(ByteOrder.LITTLE_ENDIAN);
        JourneyService service = new JourneyService(Network.load(input));
        ByteArrayOutputStream manifest = new ByteArrayOutputStream();
        while (input.hasRemaining()) manifest.writeBytes(service.serve(Request.read(input)).encoded());
        return manifest.toByteArray();
    }
}
