use super::Action;
use crate::desk::domain::{Failure, Result, User};

pub struct Ticket {
    pub id: u32,
    pub owner: u32,
    pub agent: u32,
    pub priority: u32,
    pub title: String,
    pub state: String,
    pub revision: u32,
}

pub struct Summary {
    pub claimed: u32,
    pub open: u32,
    pub resolved: u32,
}

impl Ticket {
    pub fn open(user: User, id: u32, priority: u32, title: &str) -> Self {
        Self {
            id,
            owner: user.id,
            agent: 0,
            priority,
            title: title.into(),
            state: "open".into(),
            revision: 1,
        }
    }

    pub fn transition(&mut self, user: User, action: Action, revision: u32) -> Result<()> {
        if matches!(action, Action::Resolve) && self.agent != 0 && self.agent != user.id {
            return Err(Failure::Forbidden);
        }
        if self.revision != revision {
            return Err(Failure::StaleRevision);
        }
        let (phase, agent) = match (action, self.state.as_str()) {
            (Action::Claim, "open") => ("claimed", user.id),
            (Action::Resolve, "claimed") => ("resolved", self.agent),
            (Action::Reopen, "resolved") => ("open", 0),
            _ => return Err(Failure::InvalidState),
        };
        self.agent = agent;
        self.state = phase.into();
        self.revision += 1;
        Ok(())
    }
}
