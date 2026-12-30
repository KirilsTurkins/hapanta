#[path = "../mod.rs"]
mod desk;
mod settings;

use desk::{serve, Keys};
use std::io;

fn main() -> io::Result<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    let keys = Keys {
        signing: args[0].as_bytes(),
        login: args[1].as_bytes(),
    };
    serve(&keys, settings::watch_limit()?)
}
