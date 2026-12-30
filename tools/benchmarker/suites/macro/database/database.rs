mod ledger {
    #[derive(Clone, Copy)]
    pub struct Transfer {
        pub from: usize,
        pub to: usize,
        pub amount: u16,
    }
    pub struct Transaction {
        pub commit: bool,
        pub postings: [Transfer; 3],
    }
    impl Transaction {
        fn read(data: &[u8]) -> Self {
            Self {
                commit: data[0] != 0,
                postings: std::array::from_fn(|i| {
                    let p = 1 + 3 * i;
                    Transfer {
                        from: data[p] as usize,
                        to: data[p + 1] as usize,
                        amount: u16::from(data[p + 2]),
                    }
                }),
            }
        }
        pub fn apply(self, accounts: &mut AccountStore) -> bool {
            let mut staged = accounts.clone();
            for t in self.postings {
                if !staged.post(t) {
                    return false;
                }
            }
            if self.commit {
                *accounts = staged;
            }
            self.commit
        }
    }

    #[derive(Clone)]
    pub struct AccountStore([u16; 64]);
    pub struct Checkpoint(pub [u8; 128]);
    impl AccountStore {
        fn post(&mut self, t: Transfer) -> bool {
            if self.0[t.from] < t.amount {
                return false;
            }
            self.0[t.from] -= t.amount;
            self.0[t.to] += t.amount;
            true
        }
        pub fn open(header: &[u8]) -> Self {
            Self(std::array::from_fn(|i| u16::from(header[i])))
        }
        pub fn snapshot(&self) -> Checkpoint {
            let mut image = [0; 128];
            for (cell, n) in image.chunks_exact_mut(2).zip(&self.0) {
                cell.copy_from_slice(&n.to_le_bytes());
            }
            Checkpoint(image)
        }
    }
    impl Checkpoint {
        fn recover(self) -> AccountStore {
            AccountStore(std::array::from_fn(|i| {
                u16::from_le_bytes([self.0[2 * i], self.0[2 * i + 1]])
            }))
        }
    }
    pub struct RecoveryService {
        accounts: AccountStore,
    }
    impl RecoveryService {
        pub fn open(header: &[u8]) -> Self {
            Self {
                accounts: AccountStore::open(header),
            }
        }
        pub fn replay(mut self, journal: &[u8]) -> Vec<u8> {
            let mut history = Vec::with_capacity(journal.len() / 10 + 128);
            for tx in journal.chunks_exact(10).map(Transaction::read) {
                history.push(u8::from(tx.apply(&mut self.accounts)));
                if history.len() % 256 == 0 {
                    self.accounts = self.accounts.snapshot().recover();
                }
            }
            history.extend_from_slice(&self.accounts.snapshot().0);
            history
        }
    }
}

fn database(d: &Data) -> Vec<u8> {
    let (initial, journal) = d.raw.split_at(64);
    ledger::RecoveryService::open(initial).replay(journal)
}
