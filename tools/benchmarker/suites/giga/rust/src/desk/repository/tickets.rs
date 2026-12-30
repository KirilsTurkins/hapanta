use super::{
    database::{number, written},
    Database,
};
use crate::desk::domain::{Failure, Result, Summary, Ticket};

impl Database {
    pub fn ticket(&mut self, tenant: u32, id: u32) -> Result<Ticket> {
        let sql = "SELECT owner_id,agent,priority,title,phase,revision FROM tickets WHERE tenant=? AND id=?";
        let row = self.query(&format!("{sql}\ti{tenant}\ti{id}"))?;
        match row.split('\t').collect::<Vec<_>>().as_slice() {
            ["ROW", owner, agent, priority, title, state, revision] => Ok(Ticket {
                id,
                owner: number(owner)?,
                agent: number(agent)?,
                priority: number(priority)?,
                title: title.to_string(),
                state: state.to_string(),
                revision: number(revision)?,
            }),
            ["NONE"] => Err(Failure::NotFound),
            _ => Err(Failure::StorageError),
        }
    }

    pub fn insert(&mut self, tenant: u32, t: &Ticket) -> Result<()> {
        let sql = "INSERT INTO tickets(tenant,id,owner_id,agent,priority,title,phase,revision) VALUES(?,?,?,?,?,?,?,?)";
        let result = self.query(&format!(
            "{sql}\ti{tenant}\ti{}\ti{}\ti{}\ti{}\ts{}\ts{}\ti{}",
            t.id, t.owner, t.agent, t.priority, t.title, t.state, t.revision
        ))?;
        written(&result, "DUP", Failure::DuplicateTicket)
    }

    pub fn update(&mut self, tenant: u32, t: &Ticket) -> Result<()> {
        let sql =
            "UPDATE tickets SET agent=?,phase=?,revision=? WHERE tenant=? AND id=? AND revision=?";
        let result = self.query(&format!(
            "{sql}\ti{}\ts{}\ti{}\ti{tenant}\ti{}\ti{}",
            t.agent,
            t.state,
            t.revision,
            t.id,
            t.revision - 1
        ))?;
        written(&result, "NONE", Failure::StaleRevision)
    }

    pub fn summary(&mut self, tenant: u32) -> Result<Summary> {
        let sql = "SELECT COUNT(CASE WHEN phase='claimed' THEN 1 END),COUNT(CASE WHEN phase='open' THEN 1 END),COUNT(CASE WHEN phase='resolved' THEN 1 END) FROM tickets WHERE tenant=?";
        let row = self.query(&format!("{sql}\ti{tenant}"))?;
        match row.split('\t').collect::<Vec<_>>().as_slice() {
            ["ROW", claimed, open, resolved] => Ok(Summary {
                claimed: number(claimed)?,
                open: number(open)?,
                resolved: number(resolved)?,
            }),
            _ => Err(Failure::StorageError),
        }
    }
}
