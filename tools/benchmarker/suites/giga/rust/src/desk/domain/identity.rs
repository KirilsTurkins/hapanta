#[derive(Clone, Copy, PartialEq)]
pub enum Role {
    Member,
    Agent,
}
#[derive(Clone, Copy)]
pub struct User {
    pub id: u32,
    pub tenant: u32,
    pub role: Role,
}

pub struct Account {
    pub tenant: u32,
    pub role: String,
    pub proof: String,
}
