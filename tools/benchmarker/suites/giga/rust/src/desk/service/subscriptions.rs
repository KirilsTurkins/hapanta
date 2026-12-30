use crate::desk::domain::{Failure, Filter, Result, User, Watch};
use std::collections::BTreeMap;

type Key = (u32, u32, u32);

pub struct Subscriptions {
    limit: usize,
    rules: BTreeMap<Key, Watch>,
}

impl Subscriptions {
    pub fn new(limit: usize) -> Self {
        Self {
            limit,
            rules: BTreeMap::new(),
        }
    }

    pub fn put(&mut self, user: User, rule: Watch) -> Result<bool> {
        let key = (user.tenant, user.id, rule.id);
        if self.rules.len() >= self.limit && !self.rules.contains_key(&key) {
            return Err(Failure::WatchLimit);
        }
        Ok(self.rules.insert(key, rule).is_none())
    }

    pub fn get(&mut self, user: User, id: u32, remove: bool) -> Result<Watch> {
        let key = (user.tenant, user.id, id);
        let rule = if remove {
            self.rules.remove(&key)
        } else {
            self.rules.get(&key).copied()
        };
        rule.ok_or(Failure::NotFound)
    }

    pub fn matching(&self, user: User, event: Filter) -> Vec<u32> {
        self.rules
            .range((user.tenant, user.id, 0)..=(user.tenant, user.id, u32::MAX))
            .filter_map(|(_, rule)| rule.matches(event).then_some(rule.id))
            .collect()
    }
}
