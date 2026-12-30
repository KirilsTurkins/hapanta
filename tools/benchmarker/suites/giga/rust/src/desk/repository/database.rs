use crate::desk::domain::{Failure, Result};
use std::io::{self, Write};

pub struct Database {
    from_h2: io::Stdin,
    to_h2: io::Stdout,
}

pub(super) fn number(word: &str) -> Result<u32> {
    word.parse().map_err(|_| Failure::StorageError)
}

pub(super) fn written(result: &str, code: &str, conflict: Failure) -> Result<()> {
    match result {
        "OK" => Ok(()),
        r if r == code => Err(conflict),
        _ => Err(Failure::StorageError),
    }
}

impl Database {
    pub fn new() -> Self {
        Self {
            from_h2: io::stdin(),
            to_h2: io::stdout(),
        }
    }

    pub(super) fn query(&mut self, statement: &str) -> Result<String> {
        writeln!(self.to_h2, "{statement}").map_err(|_| Failure::StorageError)?;
        self.to_h2.flush().map_err(|_| Failure::StorageError)?;
        let mut line = String::new();
        self.from_h2
            .read_line(&mut line)
            .map_err(|_| Failure::StorageError)?;
        if line.pop() != Some('\n') || line == "FAIL" {
            return Err(Failure::StorageError);
        }
        Ok(line)
    }

    pub fn control(&mut self, command: &str) -> Result<()> {
        if self.query(command)? == "OK" {
            Ok(())
        } else {
            Err(Failure::StorageError)
        }
    }
}
