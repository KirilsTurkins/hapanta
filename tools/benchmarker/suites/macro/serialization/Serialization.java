import java.nio.charset.StandardCharsets;

final class Serialization {
    record Event(byte level, int id, byte[] input, int start, int end) {}

    static final class LogReader {
        final byte[] input;
        int cursor;

        LogReader(byte[] input) { this.input = input; }

        boolean hasNext() { return cursor < input.length; }

        Event next() {
            int p = cursor, id = 0;
            for (int i = p + 2; i < p + 6; i++) id = id * 10 + input[i] - '0';
            cursor += 7;
            while (input[cursor] != '\n') cursor++;
            return new Event(input[p], id, input, p + 7, cursor++);
        }
    }

    static final class RetryIndex {
        final boolean[] seen = new boolean[20000];

        boolean first(Event event) {
            int key = event.id() + (event.level() == 'E' ? 10000 : 0);
            if (seen[key]) return false;
            seen[key] = true;
            return true;
        }
    }

    static final class Statistics {
        int kept, filtered, duplicates;
    }

    static final class EventWriter {
        final StringBuilder out = new StringBuilder();

        private void redact(Event event) {
            for (int pos = event.start(); pos < event.end(); pos++) {
                char c = (char) event.input()[pos];
                if (c >= '0' && c <= '9') c = '*';
                else if (c == '\t') {
                    out.append('\\');
                    c = 't';
                } else if (c == '"' || c == '\\') out.append('\\');
                out.append(c);
            }
        }

        void write(Event event) {
            out.append("{\"id\":").append(event.id()).append(",\"level\":\"")
                .append((char) event.level()).append("\",\"msg\":\"");
            redact(event);
            out.append("\"}\n");
        }

        byte[] finish(Statistics stats) {
            out.append("{\"kept\":").append(stats.kept).append(",\"filtered\":")
                .append(stats.filtered).append(",\"duplicates\":").append(stats.duplicates).append("}\n");
            return out.toString().getBytes(StandardCharsets.US_ASCII);
        }
    }

    static final class Gateway {
        final RetryIndex retries = new RetryIndex();
        final Statistics stats = new Statistics();

        byte[] publish(LogReader reader) {
            EventWriter writer = new EventWriter();
            while (reader.hasNext()) {
                Event event = reader.next();
                if (event.level() != 'W' && event.level() != 'E') stats.filtered++;
                else if (!retries.first(event)) stats.duplicates++;
                else {
                    writer.write(event);
                    stats.kept++;
                }
            }
            return writer.finish(stats);
        }
    }

    static byte[] serialization(Data d) {
        return new Gateway().publish(new LogReader(d.raw));
    }
}
