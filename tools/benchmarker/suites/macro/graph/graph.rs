mod transit {
    #[derive(Copy, Clone, PartialEq)]
    pub struct Request {
        from: u16,
        to: u16,
        closed: u16,
    }
    impl Request {
        fn slot(self) -> usize {
            (31 * usize::from(self.from) + 7 * usize::from(self.to) + usize::from(self.closed)) % 64
        }
    }
    pub struct Reader<'a>(pub &'a [u8]);
    impl Reader<'_> {
        fn word(&mut self) -> u16 {
            let n = u16::from_le_bytes([self.0[0], self.0[1]]);
            self.0 = &self.0[2..];
            n
        }
        pub fn next(&mut self) -> Option<Request> {
            if self.0.is_empty() {
                return None;
            }
            Some(Request {
                from: self.word(),
                to: self.word(),
                closed: self.word(),
            })
        }
    }

    struct Planner {
        links: Vec<[u16; 4]>,
        parent: Vec<u16>,
        queue: Vec<u16>,
    }
    impl Planner {
        fn load(r: &mut Reader) -> Self {
            let n = r.word() as usize;
            let links = (0..n).map(|_| std::array::from_fn(|_| r.word())).collect();
            Self {
                links,
                parent: vec![0; n],
                queue: Vec::with_capacity(n),
            }
        }
        fn trace(&mut self, mut v: u16) -> &[u16] {
            self.queue.clear();
            loop {
                self.queue.push(v);
                if self.parent[v as usize] == v {
                    break;
                }
                v = self.parent[v as usize];
            }
            self.queue.reverse();
            &self.queue
        }
        fn route(&mut self, q: Request) -> &[u16] {
            if q.from == q.closed || q.to == q.closed {
                return &[];
            }
            self.parent.fill(u16::MAX);
            self.parent[q.from as usize] = q.from;
            self.queue.clear();
            self.queue.push(q.from);
            let mut head = 0;
            while head < self.queue.len() {
                let v = self.queue[head];
                head += 1;
                if v == q.to {
                    return self.trace(v);
                }
                for next in self.links[v as usize] {
                    if next == q.closed || self.parent[next as usize] != u16::MAX {
                        continue;
                    }
                    self.parent[next as usize] = v;
                    self.queue.push(next);
                }
            }
            &[]
        }
    }

    #[derive(Default)]
    struct Itinerary {
        key: Option<Request>,
        bytes: Vec<u8>,
    }
    impl Itinerary {
        fn replace(&mut self, q: Request, path: &[u16]) {
            self.key = Some(q);
            self.bytes.clear();
            for v in [q.from, q.to, q.closed, path.len() as u16]
                .into_iter()
                .chain(path.iter().copied())
            {
                self.bytes.extend_from_slice(&v.to_le_bytes());
            }
        }
    }
    pub struct JourneyService {
        planner: Planner,
        cache: [Itinerary; 64],
    }
    impl JourneyService {
        pub fn new(r: &mut Reader) -> Self {
            Self {
                planner: Planner::load(r),
                cache: std::array::from_fn(|_| Itinerary::default()),
            }
        }
        pub fn serve(&mut self, q: Request) -> &[u8] {
            let hit = &mut self.cache[q.slot()];
            if hit.key != Some(q) {
                hit.replace(q, self.planner.route(q));
            }
            &hit.bytes
        }
    }
}

fn graph(d: &Data) -> Vec<u8> {
    let mut reader = transit::Reader(&d.raw);
    let mut service = transit::JourneyService::new(&mut reader);
    let mut manifest = Vec::new();
    while let Some(q) = reader.next() {
        manifest.extend_from_slice(service.serve(q));
    }
    manifest
}
