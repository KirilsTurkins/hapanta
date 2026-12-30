use super::{request::Request, response::Response, router::Route};
use crate::desk::{
    domain::{Failure, Result},
    repository::Database,
    security::Keys,
    service::{login, Workflow},
};

pub(super) fn handle(req: Request, keys: &Keys, db: &mut Database) -> Result<Response> {
    let route = Route::parse(req.path).ok_or(Failure::NotFound)?;
    if route.method() != req.method {
        return Err(Failure::MethodNotAllowed);
    }
    if matches!(route, Route::Login) {
        let (id, key) = req.login()?;
        return login(db, keys, id, key).map(Response::Token);
    }
    let user = keys.verify(req.auth).ok_or(Failure::Unauthenticated)?;
    if !route.allowed(user.role) {
        return Err(Failure::Forbidden);
    }
    let mut tickets = Workflow(db);
    Ok(match route {
        Route::Summary => Response::Summary(tickets.summary(user)?),
        Route::Read(id) => Response::Ticket(tickets.read(user, id)?),
        Route::Create => Response::Created(tickets.create(user, req.create()?)?),
        Route::Change(id, action) => {
            Response::Ticket(tickets.change(user, id, action, req.change()?)?)
        }
        Route::Login => unreachable!(),
    })
}
