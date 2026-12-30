use super::{
    credentials::{equal, mac},
    Keys,
};
use crate::desk::{
    codec::{
        base64::{decode, encode},
        json::{id, Cursor},
    },
    domain::{Account, Role, User},
};

const NOW: u64 = 1700000000;
const HEADER: &str = "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.";

impl Keys<'_> {
    pub fn issue(&self, id: u32, account: &Account) -> String {
        let claims = format!(
            r#"{{"aud":"giga","exp":{},"iat":{NOW},"iss":"desk","role":"{}","sub":"{id}","tenant":{}}}"#,
            NOW + 3600,
            account.role,
            account.tenant
        );
        let input = format!("{HEADER}{}", encode(claims.as_bytes()));
        let signature = encode(&mac(self.signing, &input));
        format!("{input}.{signature}")
    }

    pub fn verify(&self, authorization: &str) -> Option<User> {
        let (input, signature) = authorization.strip_prefix("Bearer ")?.rsplit_once('.')?;
        let payload = input.strip_prefix(HEADER)?;
        if !equal(&encode(&mac(self.signing, input)), signature) {
            return None;
        }
        let raw = decode(payload)?;
        let mut c = Cursor(&raw);
        c.literal(r#"{"aud":"giga","exp":"#)?;
        let exp = c.time()?;
        c.literal(r#","iat":"#)?;
        let iat = c.time()?;
        if iat > NOW || NOW >= exp || exp != iat + 3600 {
            return None;
        }
        c.literal(r#","iss":"desk","role":"#)?;
        let role = match c.string()? {
            "member" => Role::Member,
            "agent" => Role::Agent,
            _ => return None,
        };
        c.literal(r#","sub":"#)?;
        let id = id(c.string()?)?;
        c.literal(r#","tenant":"#)?;
        let tenant = c.number()?;
        c.finish()?;
        Some(User { id, tenant, role })
    }
}
