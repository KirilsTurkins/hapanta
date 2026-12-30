package desk.controller;

import desk.codec.Json;
import desk.codec.Xml;
import desk.domain.Failure;
import desk.domain.tickets.Ticket;
import desk.domain.watches.Watch;
import java.util.List;
import java.util.StringJoiner;
import java.util.function.Consumer;
import static desk.domain.Failure.Reason.NOT_ACCEPTABLE;

public final class Response {
    private final int code;
    private final Consumer<Fields> payload;

    private Response(int code, Consumer<Fields> payload) {
        this.code = code;
        this.payload = payload;
    }

    public int code() { return code; }

    public String encode(String media) {
        var fields = new Fields(media.equals(Request.XML));
        payload.accept(fields);
        return fields.output.toString();
    }

    // Only validated ASCII domain values reach these scalar encoders.
    private static final class Fields {
        private final boolean xml;
        private final StringJoiner output;

        Fields(boolean xml) {
            this.xml = xml;
            output = xml ? new StringJoiner("", "<response>", "</response>") : new StringJoiner(",", "{", "}");
        }

        void put(String name, int n) { write(name, Integer.toString(n), false); }
        void put(String name, String text) { write(name, text, true); }

        void ids(List<Integer> ids) {
            var values = xml ? new StringJoiner("") : new StringJoiner(",", "[", "]");
            for (int id : ids) values.add(xml ? Xml.element("id", Integer.toString(id)) : Integer.toString(id));
            write("ids", values.toString(), false);
        }

        private void write(String name, String value, boolean quote) {
            output.add(xml ? Xml.element(name, value) : Json.field(name, value, quote));
        }
    }

    public static Response unacceptable() { return failure(new Failure(NOT_ACCEPTABLE)); }

    static Response failure(Failure e) {
        int status = switch (e.reason()) {
            case INVALID_BODY -> 400;
            case UNAUTHENTICATED -> 401;
            case FORBIDDEN -> 403;
            case NOT_FOUND -> 404;
            case METHOD_NOT_ALLOWED -> 405;
            case DUPLICATE_TICKET, STALE_REVISION, INVALID_STATE, DUPLICATE_OPERATION, WATCH_LIMIT -> 409;
            case NOT_ACCEPTABLE -> 406;
            case UNSUPPORTED_MEDIA -> 415;
            case STORAGE_ERROR -> 500;
        };
        return new Response(status, fields -> fields.put("error", e.getMessage()));
    }

    static Response token(String token) {
        return new Response(200, f -> f.put("token", token));
    }

    static Response ticket(int status, Ticket t) {
        return new Response(status, f -> {
            f.put("agent", t.agent());
            f.put("id", t.id());
            f.put("owner", t.owner());
            f.put("priority", t.priority());
            f.put("revision", t.revision());
            f.put("state", t.state());
            f.put("title", t.title());
        });
    }

    static Response summary(Ticket.Summary totals) {
        return new Response(200, f -> {
            f.put("claimed", totals.claimed());
            f.put("open", totals.open());
            f.put("resolved", totals.resolved());
        });
    }

    static Response watch(int status, Watch watch) {
        return new Response(status, f -> {
            f.put("id", watch.id());
            f.put("priority", watch.filter().priority());
            f.put("state", watch.filter().state());
        });
    }

    static Response matches(List<Integer> ids) { return new Response(200, f -> f.ids(ids)); }
}
