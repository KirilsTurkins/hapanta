package desk.controller;

import desk.codec.Json;
import desk.codec.Xml;
import desk.domain.Failure;
import desk.domain.tickets.Command;
import desk.domain.watches.Filter;
import java.util.List;
import java.util.regex.Pattern;
import java.util.stream.Collectors;
import static desk.domain.Failure.Reason.*;
import static java.lang.Integer.parseInt;

public record Request(String method, String path, String authorization, String media, String body) {
    public static final String JSON = "application/json";
    public static final String XML = "application/xml";

    private record Field(String name, Pattern syntax, boolean quoted) {
        String fragment() { return Json.field(name, syntax.pattern(), quoted); }
    }

    // Compile the ordered JSON grammar once. The XML reader uses the very
    // same field order and scalar restrictions after reading the envelope.
    private record Form(List<Field> fields, List<String> names, Pattern json) {
        Form(List<Field> fields) {
            this(fields, fields.stream().map(Field::name).toList(),
                    Pattern.compile(fields.stream().map(Field::fragment).collect(Collectors.joining(",", "\\{", "\\}"))));
        }

        String[] xml(String body) {
            var values = Xml.read(body, names);
            for (int i = 0; i < values.length; i++)
                if (!fields.get(i).syntax().matcher(values[i]).matches()) throw new Failure(INVALID_BODY);
            return values;
        }
    }

    private static Field id(String name) { return new Field(name, Pattern.compile(Json.ID), false); }
    private static final Field PRIORITY = new Field("priority", Pattern.compile("([1-5])"), false);
    private static final Form LOGIN = new Form(List.of(id("id"), new Field("key", Pattern.compile("([0-9a-f]{64})"), true)));
    private static final Form CREATE = new Form(List.of(id("id"), id("op"), PRIORITY,
            new Field("title", Pattern.compile("([a-zA-Z0-9 .-]{1,60})"), true)));
    private static final Form CHANGE = new Form(List.of(id("op"), id("revision")));
    private static final Form FILTER = new Form(List.of(PRIORITY, new Field("state", Pattern.compile("(open|claimed|resolved)"), true)));

    private String[] parse(Form form) {
        return switch (media) {
            case JSON -> Json.read(body, form.json());
            case XML -> form.xml(body);
            default -> throw new Failure(UNSUPPORTED_MEDIA);
        };
    }

    record Login(int id, String key) {}

    Login login() {
        var f = parse(LOGIN);
        return new Login(parseInt(f[0]), f[1]);
    }

    Command.Create create() {
        var f = parse(CREATE);
        return new Command.Create(parseInt(f[0]), parseInt(f[1]), parseInt(f[2]), f[3]);
    }

    Command.Change change() {
        var f = parse(CHANGE);
        return new Command.Change(parseInt(f[0]), parseInt(f[1]));
    }

    Filter filter() {
        var f = parse(FILTER);
        return new Filter(parseInt(f[0]), f[1]);
    }
}
