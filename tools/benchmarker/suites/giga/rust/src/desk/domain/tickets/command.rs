pub enum Action {
    Claim,
    Resolve,
    Reopen,
}

pub struct Change {
    pub op: u32,
    pub revision: u32,
}

pub struct Create<'a> {
    pub id: u32,
    pub op: u32,
    pub priority: u32,
    pub title: &'a str,
}

impl<'a> Create<'a> {
    pub fn new(id: u32, op: u32, priority: u32, title: &'a str) -> Option<Self> {
        ((1..=5).contains(&priority)
            && (1..=60).contains(&title.len())
            && title
                .bytes()
                .all(|b| b.is_ascii_alphanumeric() || b" .-".contains(&b)))
        .then_some(Self {
            id,
            op,
            priority,
            title,
        })
    }
}
