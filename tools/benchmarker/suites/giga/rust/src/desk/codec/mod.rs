pub mod base64;
pub mod json;
pub mod xml;

pub enum Form<'a> {
    Json(json::Object<'a>),
    Xml(xml::Object<'a>),
}

impl<'a> Form<'a> {
    pub fn number(&mut self, name: &str) -> Option<u32> {
        match self {
            Self::Json(input) => input.number(name),
            Self::Xml(input) => json::id(input.text(name)?),
        }
    }

    pub fn text(&mut self, name: &str) -> Option<&'a str> {
        match self {
            Self::Json(input) => input.text(name),
            Self::Xml(input) => input.text(name),
        }
    }

    pub fn finish(self) -> Option<()> {
        match self {
            Self::Json(input) => input.finish(),
            Self::Xml(input) => input.finish(),
        }
    }
}
