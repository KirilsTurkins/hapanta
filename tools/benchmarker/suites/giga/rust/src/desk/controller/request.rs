use crate::desk::{
    codec::{json, xml, Form},
    domain::{Change, Create, Failure, Filter, Result},
};

#[derive(Default)]
pub(crate) struct Request<'a> {
    pub method: &'a str,
    pub path: &'a str,
    pub auth: &'a str,
    pub media: &'a str,
    pub accept: &'a str,
    pub body: String,
}

impl Request<'_> {
    fn decode<'b, T>(&'b self, read: impl FnOnce(&mut Form<'b>) -> Option<T>) -> Result<T> {
        let mut form = match self.media {
            "application/json" => Form::Json(json::Object::new(&self.body)),
            "application/xml" => {
                Form::Xml(xml::Object::new(&self.body).ok_or(Failure::InvalidBody)?)
            }
            _ => return Err(Failure::UnsupportedMedia),
        };
        let value = read(&mut form).ok_or(Failure::InvalidBody)?;
        form.finish().ok_or(Failure::InvalidBody)?;
        Ok(value)
    }

    pub(super) fn login(&self) -> Result<(u32, &str)> {
        self.decode(|form| {
            let id = form.number("id")?;
            let key = form.text("key")?;
            (key.len() == 64
                && key
                    .bytes()
                    .all(|b| b.is_ascii_digit() || matches!(b, b'a'..=b'f')))
            .then_some((id, key))
        })
    }

    pub(super) fn create(&self) -> Result<Create<'_>> {
        self.decode(|form| {
            Create::new(
                form.number("id")?,
                form.number("op")?,
                form.number("priority")?,
                form.text("title")?,
            )
        })
    }

    pub(super) fn change(&self) -> Result<Change> {
        self.decode(|form| {
            Some(Change {
                op: form.number("op")?,
                revision: form.number("revision")?,
            })
        })
    }

    pub(super) fn filter(&self) -> Result<Filter> {
        self.decode(|form| Filter::new(form.number("priority")?, form.text("state")?))
    }
}
