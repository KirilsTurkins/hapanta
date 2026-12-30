use crate::desk::{
    codec::json::id,
    domain::{Action, Role},
};

pub(super) enum Route {
    Login,
    Create,
    Read(u32),
    Change(u32, Action),
    Summary,
}

impl Route {
    pub(super) fn parse(path: &str) -> Option<Self> {
        Some(match path {
            "/v1/session" => Self::Login,
            "/v1/summary" => Self::Summary,
            "/v1/tickets" => Self::Create,
            _ => {
                let tail = path.strip_prefix("/v1/tickets/")?;
                match tail.split_once('/') {
                    None => Self::Read(id(tail)?),
                    Some((num, action)) => Self::Change(
                        id(num)?,
                        match action {
                            "claim" => Action::Claim,
                            "resolve" => Action::Resolve,
                            "reopen" => Action::Reopen,
                            _ => return None,
                        },
                    ),
                }
            }
        })
    }

    pub(super) fn method(&self) -> &'static str {
        match self {
            Self::Read(_) | Self::Summary => "GET",
            _ => "POST",
        }
    }

    pub(super) fn allowed(&self, role: Role) -> bool {
        match self {
            Self::Create | Self::Change(_, Action::Reopen) => role == Role::Member,
            Self::Summary | Self::Change(_, _) => role == Role::Agent,
            _ => true,
        }
    }
}
