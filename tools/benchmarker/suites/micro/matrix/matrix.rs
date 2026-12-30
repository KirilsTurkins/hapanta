fn matvec(d: &Data) -> i64 {
    d.x.chunks_exact(d.n)
        .map(|row| {
            let y = row.iter().zip(&d.y).map(|(x, b)| x * b).sum::<f64>();
            y * y
        })
        .sum::<f64>() as i64
}

fn matmul(d: &Data) -> i64 {
    let n = d.n;
    let mut z = vec![0.0; n * n];
    for (row, left) in z.chunks_exact_mut(n).zip(d.x.chunks_exact(n)) {
        for (&x, right) in left.iter().zip(d.y.chunks_exact(n)) {
            for (p, &y) in row.iter_mut().zip(right) {
                *p += x * y;
            }
        }
    }
    z.iter().map(|x| x * x).sum::<f64>() as i64
}

fn box_blur(d: &Data) -> i64 {
    let (n, a) = (d.n, &d.a);
    let sum = |i: usize| a[i - 1] + a[i] + a[i + 1];
    let mut count = 0;
    for y in 1..n - 1 {
        for i in y * n + 1..(y + 1) * n - 1 {
            count += i32::from(sum(i - n) + sum(i) + sum(i + n) >= 1152);
        }
    }
    count as i64
}

fn sobel(d: &Data) -> i64 {
    let (n, a) = (d.n, &d.a);
    let mut count = 0;
    for y in 1..n - 1 {
        for i in y * n + 1..(y + 1) * n - 1 {
            let gx = a[i - n + 1] - a[i - n - 1] + 2 * (a[i + 1] - a[i - 1]) + a[i + n + 1]
                - a[i + n - 1];
            let gy = a[i + n - 1] - a[i - n - 1] + 2 * (a[i + n] - a[i - n]) + a[i + n + 1]
                - a[i - n + 1];
            count += i32::from(gx.abs() + gy.abs() >= 384);
        }
    }
    count as i64
}

fn transpose(d: &Data) -> i64 {
    let mut out = vec![0; d.a.len()];
    for (i, row) in d.a.chunks_exact(d.n).enumerate() {
        for (j, &x) in row.iter().enumerate() {
            out[j * d.n + i] = x;
        }
    }
    out.iter()
        .enumerate()
        .map(|(i, x)| x * (1 + (i % 16) as i32))
        .sum::<i32>() as i64
}
