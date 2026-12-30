// The desk profile accepts an ordered sequence of plain scalar elements.
// No general markup, attributes or character references are interpreted.
pub struct Object<'a>(&'a str);

impl<'a> Object<'a> {
    pub fn new(input: &'a str) -> Option<Self> {
        Some(Self(
            input
                .strip_prefix("<request>")?
                .strip_suffix("</request>")?,
        ))
    }

    pub fn text(&mut self, name: &str) -> Option<&'a str> {
        let start = self
            .0
            .strip_prefix('<')?
            .strip_prefix(name)?
            .strip_prefix('>')?;
        let (value, rest) = start.split_once('<')?;
        self.0 = rest
            .strip_prefix('/')?
            .strip_prefix(name)?
            .strip_prefix('>')?;
        Some(value)
    }

    pub fn finish(self) -> Option<()> {
        self.0.is_empty().then_some(())
    }
}
