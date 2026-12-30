const URL: &[u8] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
pub fn encode(data: &[u8]) -> String {
    let mut out = String::with_capacity((8 * data.len()).div_ceil(6));
    let (mut value, mut bits) = (0u32, 0);
    for &byte in data {
        value = value << 8 | u32::from(byte);
        bits += 8;
        while bits >= 6 {
            bits -= 6;
            out.push(URL[((value >> bits) & 63) as usize] as char);
        }
    }
    if bits != 0 {
        out.push(URL[((value << (6 - bits)) & 63) as usize] as char)
    }
    out
}

pub fn decode(s: &str) -> Option<String> {
    if s.is_empty() || s.len() % 4 == 1 {
        return None;
    }
    let mut raw = Vec::with_capacity(s.len() * 3 / 4);
    let (mut value, mut bits) = (0u32, 0);
    for byte in s.bytes() {
        let n = match byte {
            b'A'..=b'Z' => byte - b'A',
            b'a'..=b'z' => byte - b'a' + 26,
            b'0'..=b'9' => byte - b'0' + 52,
            b'-' => 62,
            b'_' => 63,
            _ => return None,
        };
        value = value << 6 | u32::from(n);
        bits += 6;
        if bits >= 8 {
            bits -= 8;
            raw.push((value >> bits) as u8);
        }
    }
    if value & ((1 << bits) - 1) != 0 {
        return None;
    }
    String::from_utf8(raw).ok()
}
