#[derive(Clone, Copy)]
pub struct Filter {
    pub priority: u32,
    pub state: &'static str,
}

impl Filter {
    pub fn new(priority: u32, state: &str) -> Option<Self> {
        if !(1..=5).contains(&priority) {
            return None;
        }
        let state = match state {
            "open" => "open",
            "claimed" => "claimed",
            "resolved" => "resolved",
            _ => return None,
        };
        Some(Self { priority, state })
    }
    pub fn accepts(self, event: Self) -> bool {
        self.priority <= event.priority && self.state == event.state
    }
}
