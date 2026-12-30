use crate::desk::{
    domain::{Action, Change, Create, Failure, Result, Role, Summary, Ticket, User},
    repository::Database,
};

pub struct Workflow<'a>(pub &'a mut Database);

impl Workflow<'_> {
    pub fn summary(&mut self, user: User) -> Result<Summary> {
        self.0.summary(user.tenant)
    }

    pub fn read(&mut self, user: User, id: u32) -> Result<Ticket> {
        let t = self.0.ticket(user.tenant, id)?;
        if user.role == Role::Member && user.id != t.owner {
            return Err(Failure::Forbidden);
        }
        Ok(t)
    }

    pub fn create(&mut self, user: User, command: Create<'_>) -> Result<Ticket> {
        self.mutate(user, command.op, |desk| {
            let t = Ticket::open(user, command.id, command.priority, command.title);
            desk.0.insert(user.tenant, &t)?;
            Ok(t)
        })
    }

    pub fn change(
        &mut self,
        user: User,
        id: u32,
        action: Action,
        command: Change,
    ) -> Result<Ticket> {
        self.mutate(user, command.op, |desk| {
            let mut t = desk.read(user, id)?;
            t.transition(user, action, command.revision)?;
            desk.0.update(user.tenant, &t)?;
            Ok(t)
        })
    }

    fn mutate(
        &mut self,
        user: User,
        op: u32,
        write: impl FnOnce(&mut Self) -> Result<Ticket>,
    ) -> Result<Ticket> {
        self.0.control("BEGIN")?;
        let result = write(self).and_then(|ticket| {
            self.0.event(user, op, &ticket)?;
            self.0.control("COMMIT")?;
            Ok(ticket)
        });
        if result.is_err() {
            self.0.control("ROLLBACK")?
        }
        result
    }
}
