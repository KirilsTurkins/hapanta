use crate::desk::domain::{Failure, Result, Summary, Ticket, Watch};
use std::fmt::{Display, Write};

pub(super) enum Response {
    Token(String),
    Created(Ticket),
    Ticket(Ticket),
    Summary(Summary),
    Watch { rule: Watch, created: bool },
    Matches(Vec<u32>),
}

#[derive(Clone, Copy)]
pub(super) enum Media {
    Json,
    Xml,
}

struct Body {
    media: Media,
    text: String,
}

impl Body {
    fn new(media: Media) -> Self {
        let mut text = String::with_capacity(256);
        text.push_str(match media {
            Media::Json => "{",
            Media::Xml => "<response>",
        });
        Self { media, text }
    }

    // Only validated domain scalars reach the writer.
    fn field(&mut self, name: &str, value: impl Display, quote: bool) {
        match self.media {
            Media::Xml => write!(self.text, "<{name}>{value}</{name}>"),
            Media::Json => {
                if self.text.len() > 1 {
                    self.text.push(',');
                }
                let q = if quote { "\"" } else { "" };
                write!(self.text, "\"{name}\":{q}{value}{q}")
            }
        }
        .unwrap()
    }

    fn number(&mut self, name: &str, value: u32) {
        self.field(name, value, false);
    }
    fn string(&mut self, name: &str, value: &str) {
        self.field(name, value, true);
    }

    fn ticket(&mut self, t: Ticket) {
        self.number("agent", t.agent);
        self.number("id", t.id);
        self.number("owner", t.owner);
        self.number("priority", t.priority);
        self.number("revision", t.revision);
        self.string("state", &t.state);
        self.string("title", &t.title);
    }

    fn matches(&mut self, ids: &[u32]) {
        match self.media {
            Media::Xml => {
                self.text.push_str("<ids>");
                for id in ids {
                    self.number("id", *id);
                }
                self.text.push_str("</ids>");
            }
            Media::Json => {
                self.text.push_str("\"ids\":[");
                for (i, id) in ids.iter().enumerate() {
                    if i != 0 {
                        self.text.push(',');
                    }
                    write!(self.text, "{id}").unwrap();
                }
                self.text.push(']');
            }
        }
    }

    fn finish(mut self) -> (&'static str, String) {
        let media = match self.media {
            Media::Json => {
                self.text.push('}');
                "application/json"
            }
            Media::Xml => {
                self.text.push_str("</response>");
                "application/xml"
            }
        };
        (media, self.text)
    }
}

fn failure(error: Failure) -> (u16, &'static str) {
    use Failure::*;
    match error {
        InvalidBody => (400, "invalid_body"),
        Unauthenticated => (401, "unauthenticated"),
        Forbidden => (403, "forbidden"),
        NotFound => (404, "not_found"),
        MethodNotAllowed => (405, "method_not_allowed"),
        NotAcceptable => (406, "not_acceptable"),
        UnsupportedMedia => (415, "unsupported_media"),
        DuplicateTicket => (409, "duplicate_ticket"),
        StaleRevision => (409, "stale_revision"),
        InvalidState => (409, "invalid_state"),
        DuplicateOperation => (409, "duplicate_operation"),
        WatchLimit => (409, "watch_limit"),
        StorageError => (500, "storage_error"),
    }
}

pub(super) fn encode(outcome: Result<Response>, media: Media) -> String {
    let mut fields = Body::new(media);
    let code = match outcome {
        Err(err) => {
            let (code, reason) = failure(err);
            fields.string("error", reason);
            code
        }
        Ok(Response::Token(token)) => {
            fields.string("token", &token);
            200
        }
        Ok(Response::Ticket(t)) => {
            fields.ticket(t);
            200
        }
        Ok(Response::Created(t)) => {
            fields.ticket(t);
            201
        }
        Ok(Response::Watch { rule, created }) => {
            fields.number("id", rule.id);
            fields.number("priority", rule.filter.priority);
            fields.string("state", rule.filter.state);
            if created {
                201
            } else {
                200
            }
        }
        Ok(Response::Matches(ids)) => {
            fields.matches(&ids);
            200
        }
        Ok(Response::Summary(t)) => {
            fields.number("claimed", t.claimed);
            fields.number("open", t.open);
            fields.number("resolved", t.resolved);
            200
        }
    };
    let (media, body) = fields.finish();
    let status = match code {
        200 => "OK",
        201 => "Created",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        406 => "Not Acceptable",
        409 => "Conflict",
        415 => "Unsupported Media Type",
        500 => "Internal Server Error",
        _ => unreachable!(),
    };
    let challenge = if code == 401 {
        "WWW-Authenticate: Bearer realm=\"desk\"\r\n"
    } else {
        ""
    };
    format!("HTTP/1.1 {code} {status}\r\nContent-Type: {media}\r\nContent-Length: {}\r\n{challenge}\r\n{body}", body.len())
}
