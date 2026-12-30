package desk.repository;

import desk.domain.Failure;
import desk.domain.Identity;
import static desk.domain.Failure.Reason.UNAUTHENTICATED;

public record Accounts(Database db) {
    public record Account(Identity identity, String proof) {}

    public Account find(int id) {
        var a = db.query("SELECT tenant,kind,proof FROM accounts WHERE id=?", id);
        if (a[0].equals("NONE")) throw new Failure(UNAUTHENTICATED);
        Database.row(a, 3);
        return new Account(new Identity(id, Integer.parseInt(a[1]), a[2]), a[3]);
    }
}
