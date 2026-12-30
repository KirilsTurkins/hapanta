package desk.controller;

import desk.domain.Failure;
import desk.security.Tokens;
import desk.service.Sessions;
import desk.service.Workflow;
import static desk.domain.Failure.Reason.FORBIDDEN;

public record TicketController(Sessions sessions, Tokens tokens, Workflow tickets) {
    public Response handle(Request request) {
        try {
            var route = Router.match(request);
            if (route.action().equals("session")) {
                var form = request.login();
                return Response.token(sessions.login(form.id(), form.key()));
            }
            var user = tokens.verify(request.authorization());
            if (!route.role().isEmpty() && !user.role().equals(route.role())) throw new Failure(FORBIDDEN);
            return switch (route.action()) {
                case "summary" -> Response.summary(tickets.summary(user));
                case "read" -> Response.ticket(200, tickets.read(user, route.id()));
                case "create" -> Response.ticket(201, tickets.create(user, request.create()));
                default -> Response.ticket(200, tickets.change(user, route.id(), route.action(), request.change()));
            };
        } catch (Failure e) {
            return Response.failure(e);
        }
    }
}
