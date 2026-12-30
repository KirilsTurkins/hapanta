use crate::desk::controller::{self, Request};
use crate::desk::{repository::Database, security::Keys, service::Subscriptions};
use std::io::{self, BufRead, BufReader, Error, ErrorKind, Read, Write};
use std::net::{TcpListener, TcpStream};
use std::{sync::Mutex, thread};

fn framing() -> Error {
    Error::new(ErrorKind::InvalidData, "invalid HTTP framing")
}

fn read_request<'a>(
    input: &mut BufReader<TcpStream>,
    header: &'a mut String,
) -> io::Result<Option<Request<'a>>> {
    header.clear();
    loop {
        let n = input
            .by_ref()
            .take((8192 - header.len()) as u64)
            .read_line(header)?;
        if n == 0 && header.is_empty() {
            return Ok(None);
        }
        if n == 0 || !header.ends_with("\r\n") {
            return Err(framing());
        }
        if n == 2 {
            break;
        }
    }
    let mut lines = header.split_terminator("\r\n");
    let mut first = lines.next().ok_or_else(framing)?.split(' ');
    let mut req = Request {
        method: first.next().ok_or_else(framing)?,
        path: first.next().ok_or_else(framing)?,
        ..Request::default()
    };
    if first.next() != Some("HTTP/1.1") || first.next().is_some() {
        return Err(framing());
    }
    let mut host = "";
    let mut size = None;
    for line in lines.take_while(|line| !line.is_empty()) {
        let (key, value) = line.split_once(": ").ok_or_else(framing)?;
        if key.eq_ignore_ascii_case("host") {
            host = value
        } else if key.eq_ignore_ascii_case("authorization") {
            req.auth = value
        } else if key.eq_ignore_ascii_case("accept") {
            req.accept = value
        } else if key.eq_ignore_ascii_case("content-type") {
            req.media = value
        } else if key.eq_ignore_ascii_case("content-length") {
            if size.is_some() {
                return Err(framing());
            }
            size = value.parse::<u64>().ok();
        }
    }
    let size = size.filter(|&n| n <= 4096).ok_or_else(framing)?;
    if host != "desk.test" || input.take(size).read_to_string(&mut req.body)? as u64 != size {
        return Err(framing());
    }
    Ok(Some(req))
}

fn connection(
    stream: TcpStream,
    keys: &Keys,
    db: &Mutex<Database>,
    watch_limit: usize,
) -> io::Result<()> {
    let mut watches = Subscriptions::new(watch_limit);
    stream.set_nodelay(true)?;
    let mut socket = BufReader::new(stream);
    let mut header = String::new();
    while let Some(req) = read_request(&mut socket, &mut header)? {
        let reply = controller::dispatch(req, keys, db, &mut watches);
        socket.get_mut().write_all(reply.as_bytes())?;
    }
    Ok(())
}

pub fn serve(keys: &Keys, watch_limit: usize) -> io::Result<()> {
    let listener = TcpListener::bind(("127.0.0.1", 0))?;
    eprintln!("READY {}", listener.local_addr()?.port());
    let db = Mutex::new(Database::new());
    let (first, _) = listener.accept()?;
    let (second, _) = listener.accept()?;
    thread::scope(|scope| {
        let worker = scope.spawn(|| connection(first, keys, &db, watch_limit));
        let result = connection(second, keys, &db, watch_limit);
        worker.join().expect("client worker panicked")?;
        result
    })
}
