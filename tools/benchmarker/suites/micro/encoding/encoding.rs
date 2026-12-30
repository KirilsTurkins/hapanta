fn decimal(d: &Data) -> i64 {
    d.raw
        .chunks_exact(8)
        .map(|row| {
            row.iter()
                .fold(0i32, |x, &ch| x * 10 + i32::from(ch - b'0')) as i64
        })
        .sum()
}

fn json_escape(d: &Data) -> i64 {
    let mut size = d.raw.len() + 2;
    for &ch in &d.raw {
        size += match ch {
            8 | 9 | 10 | 12 | 13 | 34 | 92 => 1,
            0..=31 => 5,
            _ => 0,
        };
    }
    size as i64
}

fn runs(d: &Data) -> i64 {
    d.a.chunk_by(|x, y| x == y)
        .map(|s| 2 * s.len().div_ceil(255) as i64)
        .sum()
}

fn delta(d: &Data) -> i64 {
    let mut prev = 0;
    let mut size = d.n as i32;
    for &x in &d.a {
        let diff = x - prev;
        let z = (diff << 1) ^ (diff >> 31);
        size += i32::from(z >= 128) + i32::from(z >= 16384);
        prev = x;
    }
    size as i64
}

fn utf8_size(d: &Data) -> i64 {
    let mut n = d.n as i32;
    for &x in &d.a {
        n += i32::from(x >= 128) + i32::from(x >= 2048) + i32::from(x >= 65536);
    }
    i64::from(n)
}
