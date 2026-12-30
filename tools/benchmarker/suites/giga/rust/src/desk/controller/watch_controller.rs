use super::{request::Request, response::Response};
use crate::desk::{
    codec::json::id,
    domain::{Failure, Result, Role, Watch},
    security::Keys,
    service::Subscriptions,
};

pub(super) fn handle(req: Request, keys: &Keys, watches: &mut Subscriptions) -> Result<Response> {
    let tail = req
        .path
        .strip_prefix("/v1/watches/")
        .ok_or(Failure::NotFound)?;
    let target = if tail == "match" {
        None
    } else {
        Some(id(tail).ok_or(Failure::NotFound)?)
    };
    if !matches!(
        (target, req.method),
        (None, "POST") | (Some(_), "GET" | "PUT" | "DELETE")
    ) {
        return Err(Failure::MethodNotAllowed);
    }
    let user = keys.verify(req.auth).ok_or(Failure::Unauthenticated)?;
    if user.role != Role::Agent {
        return Err(Failure::Forbidden);
    }
    Ok(match target {
        None => Response::Matches(watches.matching(user, req.filter()?)),
        Some(id) if req.method == "PUT" => {
            let rule = Watch {
                id,
                filter: req.filter()?,
            };
            let created = watches.put(user, rule)?;
            Response::Watch { rule, created }
        }
        Some(id) => Response::Watch {
            rule: watches.get(user, id, req.method == "DELETE")?,
            created: false,
        },
    })
}
