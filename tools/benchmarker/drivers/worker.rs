use std::hint::black_box;
use std::io::{self, BufRead, Write};
use std::time::Instant;

struct Data {
    n: usize,
    a: Vec<i32>,
    b: Vec<i32>,
    c: Vec<i32>,
    x: Vec<f64>,
    y: Vec<f64>,
    raw: Vec<u8>,
}

// SUITE_SOURCES

fn main() {
    let args: Vec<_> = std::env::args().collect();
    let service: Option<fn(&Data) -> Vec<u8>> = match args[1].as_str() {
        // SYSTEM_CASES
        _ => None,
    };
    let run: fn(&Data) -> i64 = match args[1].as_str() {
        // SUITE_CASES
        _ => |_| panic!("unknown case"),
    };
    let stdin = io::stdin();
    let mut lines = stdin.lock().lines();
    let mut read = || -> Vec<i32> {
        lines
            .next()
            .unwrap()
            .unwrap()
            .split_ascii_whitespace()
            .map(|w| w.parse().unwrap())
            .collect()
    };
    let header = read();
    let mut d = Data {
        n: header[0] as usize,
        a: read(),
        b: read(),
        c: read(),
        x: vec![],
        y: vec![],
        raw: vec![],
    };
    match args[2].as_str() {
        "double" | "matrix" | "rows" => {
            d.x = std::mem::take(&mut d.a)
                .into_iter()
                .map(f64::from)
                .collect();
            d.y = std::mem::take(&mut d.b)
                .into_iter()
                .map(f64::from)
                .collect();
        }
        "bytes" | "system" => {
            d.raw = std::mem::take(&mut d.a)
                .into_iter()
                .map(|x| x as u8)
                .collect()
        }
        _ => {}
    }
    let original = service.map(|f| f(&d)).unwrap_or_default();
    if service.is_some() {
        let mut line = String::from("[");
        for (i, x) in original.iter().enumerate() {
            if i > 0 {
                line.push(' ');
            }
            line.push_str(&x.to_string());
        }
        println!("{}]", line);
    }
    println!("1000000000");
    io::stdout().flush().unwrap();
    for line in lines {
        let count: usize = line.unwrap().parse().unwrap();
        if count == 0 {
            return;
        }
        let (mut ticks, mut answer) = (0u128, 0i64);
        for i in 0..count {
            let value = if let Some(f) = service {
                let start = Instant::now();
                let body = black_box(f(black_box(&d)));
                ticks += start.elapsed().as_nanos();
                assert!(body == original, "system output changed");
                body.len() as i64
            } else {
                let start = Instant::now();
                let value = black_box(run(black_box(&d)));
                ticks += start.elapsed().as_nanos();
                value
            };
            if i > 0 {
                assert_eq!(answer, value, "unstable result");
            }
            answer = value;
        }
        println!("{ticks} {answer}");
        io::stdout().flush().unwrap();
    }
}
