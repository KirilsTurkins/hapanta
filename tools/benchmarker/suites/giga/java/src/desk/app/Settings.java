package desk.app;

import java.io.IOException;
import java.io.StringReader;
import java.util.Properties;
import static java.nio.charset.StandardCharsets.US_ASCII;

record Settings(int watchLimit) {
    static Settings load() throws IOException {
        try (var stream = Settings.class.getResourceAsStream("/application.properties")) {
            if (stream == null) throw new IOException("missing application.properties");
            String data = new String(stream.readAllBytes(), US_ASCII);
            var properties = new Properties();
            properties.load(new StringReader(data));
            int limit = Integer.parseInt(properties.getProperty("watches.limit"));
            String line = "watches.limit=" + limit;
            if (limit < 1 || limit > 32 ||
                    !(data.equals(line) || data.equals(line + "\n") || data.equals(line + "\r\n")))
                throw new IOException("invalid watches.limit in application.properties");
            return new Settings(limit);
        } catch (IllegalArgumentException ex) {
            throw new IOException("invalid watches.limit in application.properties", ex);
        }
    }
}
