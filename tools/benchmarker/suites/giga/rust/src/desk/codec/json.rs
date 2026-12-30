// A cursor over the fixed key order. Only unescaped strings and unsigned
// decimal integers are part of this workload's JSON profile.
pub struct Cursor<'a>(pub &'a str);
impl<'a> Cursor<'a> {
    pub fn literal(&mut self, text: &str) -> Option<()> {
        self.0 = self.0.strip_prefix(text)?;
        Some(())
    }

    pub fn string(&mut self) -> Option<&'a str> {
        self.literal("\"")?;
        let (v, rest) = self.0.split_once('"')?;
        self.0 = rest;
        Some(v)
    }
    fn digits(&mut self) -> &'a str {
        let length = self.0.bytes().take_while(u8::is_ascii_digit).count();
        let (word, rest) = self.0.split_at(length);
        self.0 = rest;
        word
    }

    pub fn number(&mut self) -> Option<u32> {
        id(self.digits())
    }

    pub fn time(&mut self) -> Option<u64> {
        let value = self.digits();
        if value.len() != 10 || value.starts_with('0') {
            return None;
        }
        value.parse().ok()
    }

    pub fn finish(self) -> Option<()> {
        (self.0 == "}").then_some(())
    }
}

pub fn id(s: &str) -> Option<u32> {
    if s.len() > 6 || s.starts_with('0') || !s.bytes().all(|b| b.is_ascii_digit()) {
        return None;
    }
    s.parse().ok()
}

pub struct Object<'a> {
    cursor: Cursor<'a>,
    first: bool,
}

impl<'a> Object<'a> {
    pub fn new(input: &'a str) -> Self {
        Self {
            cursor: Cursor(input),
            first: true,
        }
    }

    fn key(&mut self, name: &str) -> Option<()> {
        self.cursor
            .literal(if self.first { "{\"" } else { ",\"" })?;
        self.first = false;
        self.cursor.literal(name)?;
        self.cursor.literal("\":")
    }

    pub fn number(&mut self, name: &str) -> Option<u32> {
        self.key(name)?;
        self.cursor.number()
    }

    pub fn text(&mut self, name: &str) -> Option<&'a str> {
        self.key(name)?;
        self.cursor.string()
    }

    pub fn finish(self) -> Option<()> {
        self.cursor.finish()
    }
}
