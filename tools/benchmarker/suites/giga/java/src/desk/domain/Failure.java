package desk.domain;

import java.util.Locale;

// Expected outcomes can cross a transaction boundary without a stack trace.
public final class Failure extends RuntimeException {
    private static final long serialVersionUID = 1L;

    public enum Reason {
        INVALID_BODY, UNAUTHENTICATED, FORBIDDEN, NOT_FOUND, METHOD_NOT_ALLOWED, NOT_ACCEPTABLE,
        UNSUPPORTED_MEDIA, DUPLICATE_TICKET, STALE_REVISION, INVALID_STATE,
        DUPLICATE_OPERATION, WATCH_LIMIT, STORAGE_ERROR
    }

    private final Reason reason;

    public Failure(Reason reason) {
        super(reason.name().toLowerCase(Locale.ROOT), null, false, false);
        this.reason = reason;
    }

    public Reason reason() { return reason; }
}
