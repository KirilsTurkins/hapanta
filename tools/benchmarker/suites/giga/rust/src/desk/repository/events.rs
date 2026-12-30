use super::{database::written, Database};
use crate::desk::domain::{Failure, Result, Ticket, User};

impl Database {
    pub fn event(&mut self, user: User, op: u32, t: &Ticket) -> Result<()> {
        let sql = "INSERT INTO events(tenant,op,ticket,actor,phase,revision) VALUES(?,?,?,?,?,?)";
        let result = self.query(&format!(
            "{sql}\ti{}\ti{op}\ti{}\ti{}\ts{}\ti{}",
            user.tenant, t.id, user.id, t.state, t.revision
        ))?;
        written(&result, "DUP", Failure::DuplicateOperation)
    }
}
