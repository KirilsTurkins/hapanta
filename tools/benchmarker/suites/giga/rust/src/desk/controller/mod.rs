mod request;
mod response;
mod router;
mod ticket_controller;
mod watch_controller;

use crate::desk::{domain::Failure, repository::Database, security::Keys, service::Subscriptions};
pub(super) use request::Request;
use std::sync::Mutex;

pub(super) fn dispatch(
    req: Request,
    keys: &Keys,
    db: &Mutex<Database>,
    watches: &mut Subscriptions,
) -> String {
    let media = match req.accept {
        "application/xml" => response::Media::Xml,
        "application/json" | "*/*" | "" => response::Media::Json,
        _ => return response::encode(Err(Failure::NotAcceptable), response::Media::Json),
    };
    let outcome = if req.path.starts_with("/v1/watches/") {
        watch_controller::handle(req, keys, watches)
    } else {
        // Keep a whole ticket transaction on the single JDBC connection.
        ticket_controller::handle(req, keys, &mut db.lock().expect("database lock"))
    };
    response::encode(outcome, media)
}
