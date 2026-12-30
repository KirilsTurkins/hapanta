use std::io;

const PROPERTIES: &str = include_str!("../../../resources/application.properties");

pub fn watch_limit() -> io::Result<usize> {
    let line = PROPERTIES
        .strip_suffix("\r\n")
        .or_else(|| PROPERTIES.strip_suffix('\n'))
        .unwrap_or(PROPERTIES);
    let value = line.strip_prefix("watches.limit=").unwrap_or_default();
    value
        .parse::<usize>()
        .ok()
        .filter(|n| (1..=32).contains(n) && value == n.to_string())
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidData,
                "invalid watches.limit in application.properties",
            )
        })
}
