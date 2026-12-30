package desk.controller;

import desk.domain.Failure;
import java.util.regex.Pattern;
import static desk.codec.Json.ID;
import static desk.codec.Json.number;
import static desk.domain.Failure.Reason.*;

final class Router {
    private Router() {}

    private static final Pattern TICKET = Pattern.compile("/v1/tickets/" + ID + "(?:/(claim|resolve|reopen))?");

    record Route(String action, String method, String role, int id) {}

    private static Route byPath(String path) {
        return switch (path) {
            case "/v1/session" -> new Route("session", "POST", "", 0);
            case "/v1/summary" -> new Route("summary", "GET", "agent", 0);
            case "/v1/tickets" -> new Route("create", "POST", "member", 0);
            default -> {
                var m = TICKET.matcher(path);
                if (!m.matches()) throw new Failure(NOT_FOUND);
                int id = number(m, 1);
                String action = m.group(2);
                if (action == null) yield new Route("read", "GET", "", id);
                yield new Route(action, "POST", action.equals("reopen") ? "member" : "agent", id);
            }
        };
    }

    static Route match(Request request) {
        Route target = byPath(request.path());
        if (!request.method().equals(target.method())) throw new Failure(METHOD_NOT_ALLOWED);
        return target;
    }
}
