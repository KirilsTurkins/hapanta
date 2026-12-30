mod fulfillment {
    use std::collections::VecDeque;
    use std::fmt::Write;

    struct StockEvent {
        kind: u8,
        sku: usize,
        units: u32,
        time: usize,
    }
    impl StockEvent {
        fn read(data: &[u8], time: usize) -> Self {
            Self {
                kind: data[0],
                sku: data[1] as usize,
                units: data[2] as u32,
                time,
            }
        }
    }

    struct Purchase {
        placed: usize,
        remaining: u32,
    }
    impl Purchase {
        fn take(&mut self, requested: u32) -> u32 {
            let units = self.remaining.min(requested);
            self.remaining -= units;
            units
        }
    }

    struct Shipment {
        units: u32,
        age: usize,
    }
    #[derive(Default)]
    struct DeliveryStats {
        shipped: u32,
        cancelled: u32,
        deliveries: u32,
        wait: u64,
    }
    impl DeliveryStats {
        fn ship(&mut self, item: Shipment) {
            self.shipped += item.units;
            self.deliveries += 1;
            self.wait += u64::from(item.units) * item.age as u64;
        }
    }

    struct Inventory {
        orders: VecDeque<Purchase>,
        stats: DeliveryStats,
        stock: u32,
        pending: u32,
    }
    impl Inventory {
        fn new() -> Self {
            Self {
                orders: VecDeque::new(),
                stats: DeliveryStats::default(),
                stock: 12,
                pending: 0,
            }
        }
        fn consume(&mut self, mut amount: u32, time: usize, cancel: bool) {
            while amount > 0 {
                let Some(first) = self.orders.front_mut() else {
                    break;
                };
                let units = first.take(amount);
                if cancel {
                    self.stats.cancelled += units;
                } else {
                    self.stats.ship(Shipment {
                        units,
                        age: time - first.placed,
                    });
                    self.stock -= units;
                }
                amount -= units;
                self.pending -= units;
                if first.remaining == 0 {
                    self.orders.pop_front();
                }
            }
        }
        fn apply(&mut self, event: StockEvent) {
            match event.kind {
                0 => self.stock += event.units,
                1 => {
                    self.orders.push_back(Purchase {
                        placed: event.time,
                        remaining: event.units,
                    });
                    self.pending += event.units;
                }
                _ => self.consume(event.units, event.time, true),
            }
            self.consume(self.stock, event.time, false);
        }
        fn report(&self, sku: usize, out: &mut String) {
            let reorder = (20 + self.pending).saturating_sub(self.stock);
            writeln!(
                out,
                "{sku},{},{},{},{},{reorder},{},{},{}",
                self.stock,
                self.pending,
                self.stats.shipped,
                self.stats.cancelled,
                self.orders.len(),
                self.stats.deliveries,
                self.stats.wait
            )
            .unwrap();
        }
    }

    pub struct Warehouse {
        products: [Inventory; 16],
    }
    impl Warehouse {
        pub fn new() -> Self {
            Self {
                products: std::array::from_fn(|_| Inventory::new()),
            }
        }
        pub fn replay(&mut self, feed: &[u8]) {
            for (time, row) in feed.chunks_exact(3).enumerate() {
                let event = StockEvent::read(row, time);
                self.products[event.sku].apply(event);
            }
        }
        pub fn replenishment(&self) -> Vec<u8> {
            let mut out =
                String::from("sku,onhand,pending,shipped,cancelled,reorder,open,deliveries,wait\n");
            for (sku, p) in self.products.iter().enumerate() {
                p.report(sku, &mut out);
            }
            out.into_bytes()
        }
    }
}

fn computation(d: &Data) -> Vec<u8> {
    let mut warehouse = fulfillment::Warehouse::new();
    warehouse.replay(&d.raw);
    warehouse.replenishment()
}
