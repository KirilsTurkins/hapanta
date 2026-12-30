use super::Keys;
use std::ffi::c_void;
use std::fmt::Write;

// Rust's standard library has no HMAC. Use Windows CNG directly without
// a package manager or a reimplementation of SHA-256.
#[link(name = "bcrypt")]
extern "system" {
    fn BCryptHash(
        algorithm: *mut c_void,
        key: *const u8,
        key_len: u32,
        input: *const u8,
        input_len: u32,
        output: *mut u8,
        len: u32,
    ) -> i32;
}

pub(super) fn mac(key: &[u8], message: &str) -> [u8; 32] {
    const HMAC_SHA256: *mut c_void = 0xb1usize as *mut c_void; // BCRYPT_HMAC_SHA256_ALG_HANDLE
    let mut tag = [0; 32];
    // Both inputs are live, borrowed slices. CNG writes only the 32-byte tag.
    let status = unsafe {
        BCryptHash(
            HMAC_SHA256,
            key.as_ptr(),
            key.len().try_into().unwrap(),
            message.as_ptr(),
            message.len().try_into().unwrap(),
            tag.as_mut_ptr(),
            32,
        )
    };
    assert!(status >= 0, "CNG HMAC failed");
    tag
}

pub(super) fn equal(a: &str, b: &str) -> bool {
    if a.len() != b.len() {
        return false;
    }
    let mut diff = 0;
    for (x, y) in a.as_bytes().iter().zip(b.as_bytes()) {
        // Both references address readable bytes. Volatile reads keep the
        // full comparison even if an earlier byte already differed.
        diff |= unsafe { std::ptr::read_volatile(x) ^ std::ptr::read_volatile(y) };
    }
    diff == 0
}

impl Keys<'_> {
    pub fn matches(&self, key: &str, expected: &str) -> bool {
        let mut proof = String::with_capacity(64);
        for b in mac(self.login, key) {
            write!(proof, "{b:02x}").unwrap()
        }
        equal(&proof, expected)
    }
}
