package domain

// Failure values survive rollback. Only the API assigns HTTP statuses.
type Failure string

func (e Failure) Error() string { return string(e) }

const (
	WatchLimit         Failure = "watch_limit"
	Invalid            Failure = "invalid_body"
	Denied             Failure = "unauthenticated"
	Forbidden          Failure = "forbidden"
	Missing            Failure = "not_found"
	Method             Failure = "method_not_allowed"
	Unacceptable       Failure = "not_acceptable"
	Media              Failure = "unsupported_media"
	DuplicateTicket    Failure = "duplicate_ticket"
	Stale              Failure = "stale_revision"
	InvalidState       Failure = "invalid_state"
	DuplicateOperation Failure = "duplicate_operation"
	Storage            Failure = "storage_error"
)
