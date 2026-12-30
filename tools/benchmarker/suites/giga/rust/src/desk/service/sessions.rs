use crate::desk::{
    domain::{Failure, Result},
    repository::Database,
    security::Keys,
};

pub fn login(db: &mut Database, keys: &Keys, id: u32, key: &str) -> Result<String> {
    let account = db.account(id)?;
    if !keys.matches(key, &account.proof) {
        return Err(Failure::Unauthenticated);
    }
    Ok(keys.issue(id, &account))
}
