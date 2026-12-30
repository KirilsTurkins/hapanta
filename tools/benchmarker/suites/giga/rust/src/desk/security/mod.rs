mod credentials;
mod tokens;

pub struct Keys<'a> {
    pub signing: &'a [u8],
    pub login: &'a [u8],
}
