package desk.codec;

import desk.domain.Failure;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import static desk.domain.Failure.Reason.INVALID_BODY;

// The wire profile uses the same canonical integer in claims, paths and forms.
public final class Json {
    public static final String ID = "([1-9][0-9]{0,5})";
    private Json() {}

    public static String field(String name, String value, boolean quoted) {
        return "\"" + name + "\":" + (quoted ? "\"" + value + "\"" : value);
    }

    public static String[] read(String body, Pattern form) {
        var match = form.matcher(body);
        if (!match.matches()) throw new Failure(INVALID_BODY);
        var values = new String[match.groupCount()];
        for (int i = 0; i < values.length; i++) values[i] = match.group(i + 1);
        return values;
    }

    public static int number(Matcher match, int group) {
        return Integer.parseInt(match.group(group));
    }
}
