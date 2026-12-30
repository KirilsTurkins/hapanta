mod market {
    use super::{
        ledger::{AccountStore, Transaction, Transfer},
        retail::{Invoice, SalesLedger},
        verified_backup,
    };

    #[derive(Clone, Copy, PartialEq)]
    enum Status {
        Unseen,
        Paid,
        Refunded,
        Declined,
    }
    struct Request {
        id: usize,
        refund: bool,
    }
    struct Order {
        buyer: usize,
        shop: usize,
        courier: usize,
        units: u16,
        price: u16,
    }
    impl Order {
        fn settlement(&self, refund: bool) -> Transaction {
            let escrow = 56 + self.shop % 8;
            let total = self.price * self.units;
            let mut postings = [
                Transfer {
                    from: self.buyer,
                    to: escrow,
                    amount: total,
                },
                Transfer {
                    from: escrow,
                    to: 32 + self.shop,
                    amount: total - self.units,
                },
                Transfer {
                    from: escrow,
                    to: 48 + self.courier,
                    amount: self.units,
                },
            ];
            if refund {
                postings.reverse();
                for leg in &mut postings {
                    std::mem::swap(&mut leg.from, &mut leg.to);
                }
            }
            Transaction {
                commit: true,
                postings,
            }
        }
    }

    struct OrderBook<'a> {
        log: &'a [u8],
        status: Vec<Status>,
    }
    impl OrderBook<'_> {
        fn request(&self, i: usize) -> Request {
            let p = &self.log[8 * i..];
            Request {
                id: u16::from_le_bytes([p[1], p[2]]) as usize,
                refund: p[0] == 1,
            }
        }
        fn lookup(&self, id: usize) -> Order {
            let p = &self.log[8 * id..];
            Order {
                buyer: p[3] as usize,
                shop: p[4] as usize,
                courier: p[5] as usize,
                units: u16::from(p[6]),
                price: u16::from(p[7]),
            }
        }
    }

    pub struct CheckoutService<'a> {
        accounts: AccountStore,
        orders: OrderBook<'a>,
        sales: SalesLedger,
        receipts: Vec<u8>,
    }
    impl<'a> CheckoutService<'a> {
        pub fn new(input: &'a [u8]) -> Self {
            let (initial, log) = input.split_at(64);
            let n = log.len() / 8;
            Self {
                accounts: AccountStore::open(initial),
                orders: OrderBook {
                    log,
                    status: vec![Status::Unseen; n],
                },
                sales: SalesLedger::default(),
                receipts: vec![0; n],
            }
        }
        fn handle(&mut self, request: Request, day: usize) -> u8 {
            let Request { id, refund } = request;
            let status = self.orders.status[id];
            if (!refund && status != Status::Unseen) || status == Status::Refunded {
                return 3;
            }
            if refund && status != Status::Paid {
                return 4;
            }
            let order = self.orders.lookup(id);
            if !order.settlement(refund).apply(&mut self.accounts) {
                if !refund {
                    self.orders.status[id] = Status::Declined;
                }
                return 0;
            }
            self.orders.status[id] = if refund {
                Status::Refunded
            } else {
                Status::Paid
            };
            self.sales.post(Invoice {
                day,
                store: order.shop,
                kind: u8::from(refund),
                units: i64::from(order.units),
                cents: i64::from(order.price),
            });
            1 + u8::from(refund)
        }
        pub fn run(&mut self) {
            let n = self.receipts.len();
            for i in 0..n {
                let request = self.orders.request(i);
                self.receipts[i] = self.handle(request, 31 * i / n);
            }
        }
        pub fn archive_close(self) -> Vec<u8> {
            let csv = self.sales.publish();
            let balance = self.accounts.snapshot();
            let mut bundle = b"MKT1".to_vec();
            bundle.extend_from_slice(&(self.receipts.len() as u16).to_le_bytes());
            bundle.extend_from_slice(&(csv.len() as u16).to_le_bytes());
            bundle.extend_from_slice(&self.receipts);
            bundle.extend_from_slice(&balance.0);
            bundle.extend_from_slice(&csv);
            bundle.resize(bundle.len().div_ceil(1024) * 1024, 0);
            verified_backup(&bundle)
        }
    }
}

fn marketplace(d: &Data) -> Vec<u8> {
    let mut service = market::CheckoutService::new(&d.raw);
    service.run();
    service.archive_close()
}
