fn quadratic(d: &Data) -> i64 {
    d.a.iter().map(|&x| (3 * x + 5) * x + 7).sum::<i32>() as i64
}

fn dot(d: &Data) -> i64 {
    d.x.iter().zip(&d.y).map(|(x, y)| x * y).sum::<f64>() as i64
}

fn circle(d: &Data) -> i64 {
    d.a.iter()
        .zip(&d.b)
        .filter(|&(x, y)| x * x + y * y <= 100000000)
        .count() as i64
}

fn covariance(d: &Data) -> i64 {
    let (mut x, mut y, mut xy) = (0, 0, 0);
    for (&a, &b) in d.a.iter().zip(&d.b) {
        x += a;
        y += b;
        xy += a * b;
    }
    d.n as i64 * i64::from(xy) - i64::from(x) * i64::from(y)
}

fn gcd(d: &Data) -> i64 {
    d.a.iter()
        .zip(&d.b)
        .map(|(&a, &b)| {
            let (mut x, mut y) = (a, b);
            while y != 0 {
                (x, y) = (y, x % y);
            }
            x
        })
        .sum::<i32>() as i64
}
