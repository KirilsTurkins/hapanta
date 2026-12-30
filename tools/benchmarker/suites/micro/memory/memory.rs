fn stream(d: &Data) -> i64 {
    d.a.iter().sum::<i32>() as i64
}

fn gather(d: &Data) -> i64 {
    d.b.iter().map(|&i| d.a[i as usize]).sum::<i32>() as i64
}

fn walk(d: &Data) -> i64 {
    let mut node = 0;
    for _ in 0..(3 * d.n / 4 + 5) {
        node = d.a[node] as usize;
    }
    node as i64
}

fn scatter(d: &Data) -> i64 {
    let mut out = vec![0; d.n];
    for (&x, &j) in d.a.iter().zip(&d.b) {
        out[j as usize] = x;
    }
    out.iter()
        .enumerate()
        .map(|(i, x)| x * (1 + (i % 16) as i32))
        .sum::<i32>() as i64
}

fn stride(d: &Data) -> i64 {
    (0..d.n).map(|i| d.a[(i * 257) % d.n]).sum::<i32>() as i64
}
