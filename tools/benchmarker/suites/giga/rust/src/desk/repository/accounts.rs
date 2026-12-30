use super::{database::number, Database};
use crate::desk::domain::{Account, Failure, Result};

impl Database {
    pub fn account(&mut self, id: u32) -> Result<Account> {
        let row = self.query(&format!(
            "SELECT tenant,kind,proof FROM accounts WHERE id=?\ti{id}"
        ))?;
        match row.split('\t').collect::<Vec<_>>().as_slice() {
            ["ROW", tenant, role, proof] => Ok(Account {
                tenant: number(tenant)?,
                role: role.to_string(),
                proof: proof.to_string(),
            }),
            ["NONE"] => Err(Failure::Unauthenticated),
            _ => Err(Failure::StorageError),
        }
    }
}
