package desk.service;

import desk.domain.Failure;
import desk.repository.Accounts;
import desk.security.Credentials;
import desk.security.Tokens;
import static desk.domain.Failure.Reason.UNAUTHENTICATED;

public record Sessions(Accounts accounts, Credentials credentials, Tokens tokens) {
    public String login(int id, String key) {
        var account = accounts.find(id);
        if (!credentials.matches(key, account.proof())) throw new Failure(UNAUTHENTICATED);
        return tokens.issue(account.identity());
    }
}
