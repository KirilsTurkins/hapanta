mod logging {
    use std::io::Write;

    pub struct LogReader<'a>(pub &'a [u8]);
    struct Event<'a> {
        severity: u8,
        id: usize,
        message: &'a [u8],
    }
    impl<'a> LogReader<'a> {
        fn next(&mut self) -> Option<Event<'a>> {
            let end = self.0.iter().position(|v| *v == b'\n')?;
            let row = &self.0[..end];
            self.0 = &self.0[end + 1..];
            let id = row[2..6]
                .iter()
                .fold(0, |v, c| v * 10 + usize::from(c - b'0'));
            Some(Event {
                severity: row[0],
                id,
                message: &row[7..],
            })
        }
    }

    struct RetryIndex {
        seen: [bool; 20000],
    }
    impl RetryIndex {
        fn first(&mut self, event: &Event<'_>) -> bool {
            let key = event.id + if event.severity == b'E' { 10000 } else { 0 };
            !std::mem::replace(&mut self.seen[key], true)
        }
    }

    #[derive(Default)]
    struct Statistics {
        kept: usize,
        filtered: usize,
        duplicates: usize,
    }
    struct EventWriter {
        out: Vec<u8>,
    }
    impl EventWriter {
        fn redact(&mut self, message: &[u8]) {
            for &c in message {
                match c {
                    b'0'..=b'9' => self.out.push(b'*'),
                    b'\t' => self.out.extend_from_slice(b"\\t"),
                    b'"' | b'\\' => self.out.extend_from_slice(&[b'\\', c]),
                    _ => self.out.push(c),
                }
            }
        }
        fn write(&mut self, event: &Event<'_>) {
            write!(
                self.out,
                "{{\"id\":{},\"level\":\"{}\",\"msg\":\"",
                event.id, event.severity as char
            )
            .unwrap();
            self.redact(event.message);
            self.out.extend_from_slice(b"\"}\n");
        }
        fn finish(mut self, stats: Statistics) -> Vec<u8> {
            writeln!(
                self.out,
                "{{\"kept\":{},\"filtered\":{},\"duplicates\":{}}}",
                stats.kept, stats.filtered, stats.duplicates
            )
            .unwrap();
            self.out
        }
    }

    pub struct Gateway {
        index: RetryIndex,
        stats: Statistics,
    }
    impl Gateway {
        pub fn new() -> Self {
            Self {
                index: RetryIndex {
                    seen: [false; 20000],
                },
                stats: Statistics::default(),
            }
        }
        pub fn publish(mut self, mut reader: LogReader<'_>) -> Vec<u8> {
            let mut writer = EventWriter { out: Vec::new() };
            while let Some(event) = reader.next() {
                if !matches!(event.severity, b'W' | b'E') {
                    self.stats.filtered += 1;
                } else if !self.index.first(&event) {
                    self.stats.duplicates += 1;
                } else {
                    writer.write(&event);
                    self.stats.kept += 1;
                }
            }
            writer.finish(self.stats)
        }
    }
}

fn serialization(d: &Data) -> Vec<u8> {
    logging::Gateway::new().publish(logging::LogReader(&d.raw))
}
