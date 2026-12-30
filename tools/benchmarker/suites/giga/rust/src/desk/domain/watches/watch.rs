use super::Filter;

#[derive(Clone, Copy)]
pub struct Watch {
    pub id: u32,
    pub filter: Filter,
}

impl Watch {
    pub fn matches(self, event: Filter) -> bool {
        self.filter.accepts(event)
    }
}
