mod retail {
    use std::io::Write;

    pub struct Invoice {
        pub day: usize,
        pub store: usize,
        pub kind: u8,
        pub units: i64,
        pub cents: i64,
    }
    impl Invoice {
        fn parse(line: &[u8]) -> Self {
            let number = |s: &[u8]| s.iter().fold(0i64, |v, &c| v * 10 + i64::from(c - b'0'));
            Self {
                day: number(&line[..2]) as usize,
                store: number(&line[2..4]) as usize,
                kind: line[4] - b'0',
                units: number(&line[5..7]),
                cents: number(&line[7..11]),
            }
        }
        fn amount(&self) -> i64 {
            self.units * self.cents
        }
    }

    #[derive(Default)]
    struct PeriodBook {
        sales: u32,
        returns: u32,
        gross: i64,
        refund: i64,
        stores: [i64; 16],
    }
    impl PeriodBook {
        fn post(&mut self, invoice: Invoice) {
            let n = invoice.amount();
            match invoice.kind {
                0 => {
                    self.sales += 1;
                    self.gross += n;
                    self.stores[invoice.store] += n;
                }
                1 => {
                    self.returns += 1;
                    self.refund += n;
                    self.stores[invoice.store] -= n;
                }
                _ => {}
            }
        }
        fn combine(&mut self, day: &Self) {
            self.sales += day.sales;
            self.returns += day.returns;
            self.gross += day.gross;
            self.refund += day.refund;
            for (total, v) in self.stores.iter_mut().zip(day.stores) {
                *total += v;
            }
        }
        fn close(&self, id: usize, csv: &mut Vec<u8>) {
            assert_eq!(self.stores.iter().sum::<i64>(), self.gross - self.refund);
            let mut leader = 0;
            for i in 1..16 {
                if self.stores[i] > self.stores[leader] {
                    leader = i;
                }
            }
            writeln!(
                csv,
                "{id},{},{},{},{},{leader}",
                self.sales, self.returns, self.gross, self.refund
            )
            .unwrap();
        }
    }
    #[derive(Default)]
    pub struct SalesLedger {
        days: [PeriodBook; 31],
    }
    impl SalesLedger {
        pub fn post(&mut self, invoice: Invoice) {
            self.days[invoice.day].post(invoice);
        }
        pub fn ingest(&mut self, feed: &[u8]) {
            for invoice in feed.chunks_exact(12).map(Invoice::parse) {
                self.post(invoice);
            }
        }
        pub fn publish(&self) -> Vec<u8> {
            let mut out = b"day,sales,returns,gross,refund,leader\n".to_vec();
            let mut month = PeriodBook::default();
            for (i, d) in self.days.iter().enumerate() {
                month.combine(d);
                d.close(i, &mut out);
            }
            month.close(31, &mut out);
            out
        }
    }
}

fn analytics(d: &Data) -> Vec<u8> {
    let mut ledger = retail::SalesLedger::default();
    ledger.ingest(&d.raw);
    ledger.publish()
}
