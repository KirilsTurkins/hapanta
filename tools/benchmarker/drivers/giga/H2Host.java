import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.sql.*;
import java.util.HashMap;
import java.util.HexFormat;
import java.util.Map;

// One private H2 connection for the whole trial. Only one application at a
// time may send a statement. Stderr is the controller's separate control pipe.
final class H2Host {
    private final Connection db;
    private final Map<String, PreparedStatement> plans = new HashMap<>();
    private final StringBuilder trace = new StringBuilder();
    private int failureAt;
    private boolean holdInsert;

    H2Host(Connection db, Path schema, Path statements) throws Exception {
        this.db = db;
        try (var stmt = db.createStatement()) {
            for (String ddl : Files.readString(schema).split(";"))
                if (!ddl.isBlank()) stmt.execute(ddl);
        }
        // Every application must bind the same six statements. Preparing them
        // before startup avoids charging the first caller for compilation.
        for (String item : Files.readString(statements).split(";")) {
            String sql = item.strip();
            if (sql.isEmpty()) continue;
            if (plans.containsKey(sql)) throw new SQLException("Duplicate statement in contract");
            plans.put(sql, db.prepareStatement(sql));
        }
        if (plans.size() != 6) throw new SQLException("Expected the six support desk statements");
    }

    private String record(char op, String value) {
        trace.append(op);
        return value;
    }

    private String command(String line) throws SQLException {
        // Only the untimed conformance replay schedules a storage failure.
        if (trace.length() + 1 == failureAt) return record('!', "FAIL");
        switch (line) {
            case "BEGIN" -> {
                if (!db.getAutoCommit()) throw new SQLException("Nested transaction");
                db.setAutoCommit(false);
                return record('b', "OK");
            }
            case "COMMIT", "ROLLBACK" -> {
                if (db.getAutoCommit()) throw new SQLException("No open transaction");
                boolean commit = line.equals("COMMIT");
                if (commit) db.commit(); else db.rollback();
                db.setAutoCommit(true);
                return record(commit ? 'c' : 'r', "OK");
            }
        }
        String[] parts = line.split("\t", -1);
        String sql = parts[0];
        PreparedStatement stmt = plans.get(sql);
        if (stmt == null) throw new SQLException("Statement outside the support desk contract");
        stmt.clearParameters();
        for (int i = 1; i < parts.length; i++) {
            String arg = parts[i].substring(1);
            switch (parts[i].charAt(0)) {
                case 's' -> stmt.setString(i, arg);
                case 'i' -> stmt.setInt(i, Integer.parseInt(arg));
                default -> throw new SQLException("Unknown parameter type");
            }
        }
        try {
            if (!stmt.execute()) {
                return switch (stmt.getUpdateCount()) {
                    case 1 -> record('w', "OK");
                    case 0 -> record('z', "NONE");
                    default -> throw new SQLException("Unexpected update count");
                };
            }
            try (ResultSet rs = stmt.getResultSet()) {
                if (!rs.next()) return record('q', "NONE");
                var reply = new StringBuilder("ROW");
                appendRow(reply, rs);
                if (rs.next()) throw new SQLException("More than one result row");
                return record('q', reply.toString());
            }
        } catch (SQLException ex) {
            if ("23505".equals(ex.getSQLState())) return record('d', "DUP");
            throw ex;
        }
    }

    private static void appendRow(StringBuilder out, ResultSet rs) throws SQLException {
        int n = rs.getMetaData().getColumnCount();
        for (int i = 1; i <= n; i++) out.append('\t').append(rs.getString(i));
    }

    private void rows(StringBuilder out, char type, String sql) throws SQLException {
        try (var statement = db.createStatement(); var rs = statement.executeQuery(sql)) {
            while (rs.next()) {
                out.append(type);
                appendRow(out, rs);
                out.append('\n');
            }
        }
    }

    // These are independent, ordered projections, never the applications'
    // reported state. Resets and verification are outside the timed interval.
    private String control(String line) throws Exception {
        if (!db.getAutoCommit()) throw new SQLException("Leaked transaction");
        if (line.startsWith("!USER\t")) {
            String[] fields = line.split("\t");
            try (var add = db.prepareStatement("INSERT INTO accounts VALUES(?,?,?,?)")) {
                add.setInt(1, Integer.parseInt(fields[1]));
                add.setInt(2, Integer.parseInt(fields[2]));
                add.setString(3, fields[3]);
                add.setString(4, fields[4]);
                add.executeUpdate();
            }
            return "OK";
        }
        if (line.equals("!RESET") || line.startsWith("!RESET\t")) {
            String[] fields = line.split("\t", -1);
            failureAt = fields.length == 1 ? 0 : Integer.parseInt(fields[1]);
            holdInsert = fields.length == 3 && fields[2].equals("HOLD");
            if (fields.length > 2 && !holdInsert) throw new IllegalArgumentException("Invalid reset");
            try (var stmt = db.createStatement()) {
                stmt.executeUpdate("DELETE FROM events");
                stmt.executeUpdate("DELETE FROM tickets");
            }
            trace.setLength(0);
            return "OK";
        }
        if (line.equals("!AUDIT")) {
            var out = new StringBuilder();
            rows(out, 'A', "SELECT id,tenant,kind,proof FROM accounts ORDER BY id");
            rows(out, 'T', "SELECT tenant,id,owner_id,agent,priority,title,phase,revision FROM tickets ORDER BY tenant,id");
            rows(out, 'E', "SELECT tenant,op,ticket,actor,phase,revision FROM events ORDER BY tenant,op");
            byte[] digest = MessageDigest.getInstance("SHA-256").digest(out.toString().getBytes(StandardCharsets.US_ASCII));
            return HexFormat.of().formatHex(digest) + " " + trace;
        }
        throw new IllegalArgumentException("Invalid control message");
    }

    public static void main(String[] args) throws Exception {
        try (var db = DriverManager.getConnection("jdbc:h2:mem:");
             var in = new BufferedReader(new InputStreamReader(System.in, StandardCharsets.US_ASCII));
             var out = new BufferedWriter(new OutputStreamWriter(System.out, StandardCharsets.US_ASCII))) {
            var host = new H2Host(db, Path.of(args[0]), Path.of(args[1]));
            System.err.println("READY " + db.getMetaData().getDatabaseProductVersion());
            for (String line; (line = in.readLine()) != null;) {
                if (line.equals("!QUIT")) break;
                if (line.startsWith("!")) {
                    System.err.println(host.control(line));
                    continue;
                }
                try {
                    var reply = host.command(line);
                    // This barrier is armed only during the untimed concurrency check.
                    // Hold a real, uncommitted ticket write until the other controller answers.
                    if (host.holdInsert && host.trace.length() == 2) {
                        if (!line.startsWith("INSERT INTO tickets(") || !"bw".contentEquals(host.trace)
                                || db.getAutoCommit()) throw new IOException("Expected an open ticket insert");
                        host.holdInsert = false;
                        System.err.println("HELD");
                        if (!"!RELEASE".equals(in.readLine())) throw new IOException("Expected release");
                        System.err.println("OK");
                    }
                    out.write(reply);
                } catch (SQLException | IllegalArgumentException ex) {
                    out.write(host.record('!', "FAIL"));
                }
                out.write('\n');
                out.flush();
            }
        }
    }
}
