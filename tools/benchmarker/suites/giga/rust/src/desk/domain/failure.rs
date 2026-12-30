#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Failure {
    InvalidBody,
    Unauthenticated,
    Forbidden,
    NotFound,
    MethodNotAllowed,
    NotAcceptable,
    UnsupportedMedia,
    DuplicateTicket,
    StaleRevision,
    InvalidState,
    DuplicateOperation,
    WatchLimit,
    StorageError,
}

pub type Result<T> = std::result::Result<T, Failure>;
