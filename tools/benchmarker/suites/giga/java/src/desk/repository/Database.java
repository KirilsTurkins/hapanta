package desk.repository;

import desk.domain.Failure;
import java.io.*;
import static desk.domain.Failure.Reason.STORAGE_ERROR;
import static java.nio.charset.StandardCharsets.US_ASCII;

// One synchronous request and reply per bound JDBC statement.
public final class Database {
    private final BufferedReader fromH2;
    private final BufferedWriter toH2;

    public Database(InputStream input, OutputStream output) {
        fromH2 = new BufferedReader(new InputStreamReader(input, US_ASCII));
        toH2 = new BufferedWriter(new OutputStreamWriter(output, US_ASCII));
    }

    String[] query(String sql, Object... args) {
        try {
            var line = new StringBuilder(sql);
            for (Object value : args) line.append(value instanceof Integer ? "\ti" : "\ts").append(value);
            toH2.write(line.append('\n').toString());
            toH2.flush();
            String reply = fromH2.readLine();
            if (reply == null || reply.equals("FAIL")) throw new Failure(STORAGE_ERROR);
            return reply.split("\t", -1);
        } catch (IOException e) {
            throw new Failure(STORAGE_ERROR);
        }
    }

    private void control(String command) {
        if (!query(command)[0].equals("OK")) throw new Failure(STORAGE_ERROR);
    }

    static void row(String[] result, int fields) {
        if (result.length != fields + 1 || !result[0].equals("ROW")) throw new Failure(STORAGE_ERROR);
    }

    static void written(String[] result, String conflict, Failure.Reason reason) {
        if (result[0].equals(conflict)) throw new Failure(reason);
        if (!result[0].equals("OK")) throw new Failure(STORAGE_ERROR);
    }

    public void begin() { control("BEGIN"); }
    public void commit() { control("COMMIT"); }
    public void rollback() { control("ROLLBACK"); }
}
