package desk.controller;

import desk.domain.Failure;
import desk.domain.watches.Watch;
import java.util.regex.Pattern;
import desk.security.Tokens;
import desk.service.Subscriptions;
import static desk.codec.Json.ID;
import static desk.codec.Json.number;
import static desk.domain.Failure.Reason.*;

public final class WatchController {
    private static final Pattern PATH = Pattern.compile("/v1/watches/(?:match|" + ID + ")");
    private final Subscriptions rules;
    private final Tokens tokens;

    public WatchController(Tokens tokens, int limit) {
        this.tokens = tokens;
        this.rules = new Subscriptions(limit);
    }

    public Response handle(Request request) {
        try {
            var path = PATH.matcher(request.path());
            if (!path.matches()) throw new Failure(NOT_FOUND);
            boolean match = path.group(1) == null;
            String method = request.method();
            boolean fetch = method.equals("GET") || method.equals("DELETE");
            if (match ? !method.equals("POST") : !fetch && !method.equals("PUT"))
                throw new Failure(METHOD_NOT_ALLOWED);
            var user = tokens.verify(request.authorization());
            if (!user.role().equals("agent")) throw new Failure(FORBIDDEN);
            if (fetch) return Response.watch(200, rules.fetch(user, number(path, 1), method.equals("DELETE")));

            var filter = request.filter();
            if (match) return Response.matches(rules.match(user, filter));
            var watch = new Watch(number(path, 1), filter);
            return Response.watch(rules.put(user, watch) ? 201 : 200, watch);
        } catch (Failure e) {
            return Response.failure(e);
        }
    }
}
