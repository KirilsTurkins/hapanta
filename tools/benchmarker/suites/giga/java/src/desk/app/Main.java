package desk.app;

import desk.api.Server;
import desk.controller.TicketController;
import desk.repository.Accounts;
import desk.repository.Database;
import desk.security.Credentials;
import desk.security.Tokens;
import desk.service.Sessions;
import desk.service.Workflow;

public final class Main {
    public static void main(String[] args) throws Exception {
        var settings = Settings.load();
        var db = new Database(System.in, System.out);
        var tokens = new Tokens(args[0]);
        var sessions = new Sessions(new Accounts(db), new Credentials(args[1]), tokens);
        var controller = new TicketController(sessions, tokens, new Workflow(db));
        new Server(controller, tokens, settings.watchLimit()).serve();
    }
}
