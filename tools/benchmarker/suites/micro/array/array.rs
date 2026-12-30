fn filter_sum(d: &Data) -> i64 {
    d.a.iter()
        .zip(&d.b)
        .map(|(&x, &key)| if key < 64 { x } else { 0 })
        .sum::<i32>() as i64
}

fn prefix(d: &Data) -> i64 {
    let mut balance = 0;
    let mut count = 0;
    for &x in &d.a {
        balance += x;
        count += i32::from(balance > 0);
    }
    count as i64
}

fn group_total(d: &Data) -> i64 {
    let mut totals = [0; 256];
    for (&group, &amount) in d.a.iter().zip(&d.b) {
        totals[group as usize] += amount;
    }
    totals.into_iter().max().unwrap() as i64
}

fn join_prices(d: &Data) -> i64 {
    let mut price = vec![0; d.a.len()];
    for (&key, &value) in d.a.iter().zip(&d.b) {
        price[key as usize] = value;
    }
    d.c.iter().map(|&key| price[key as usize]).sum::<i32>() as i64
}

fn ranges(d: &Data) -> i64 {
    let mut sums = Vec::with_capacity(d.n + 1);
    sums.push(0);
    for &amount in &d.b {
        sums.push(sums.last().unwrap() + amount);
    }
    let find = |key| d.a.partition_point(|&x| x < key);
    d.c.iter()
        .map(|&lo| i64::from(sums[find(lo + 128)] - sums[find(lo)]))
        .sum()
}

fn rule90(d: &Data) -> i64 {
    let n = d.n;
    let mut cur = d.a.clone();
    let mut next = vec![0; n];
    for _ in 0..24 {
        next[0] = cur[n - 1] ^ cur[1];
        for (out, triple) in next[1..n - 1].iter_mut().zip(cur.windows(3)) {
            *out = triple[0] ^ triple[2];
        }
        next[n - 1] = cur[n - 2] ^ cur[0];
        std::mem::swap(&mut cur, &mut next);
    }
    cur.iter().sum::<i32>() as i64
}
