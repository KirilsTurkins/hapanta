fn lower_bound(d: &Data) -> i64 {
    d.b.iter()
        .map(|q| d.a.partition_point(|x| x < q) as i64)
        .sum()
}

fn sort_keys(d: &Data) -> i64 {
    let mut keys = d.a.clone();
    keys.sort_unstable();
    keys.iter()
        .enumerate()
        .map(|(i, &x)| (1 + (i % 16) as i32) * x)
        .sum::<i32>() as i64
}

fn linear_search(d: &Data) -> i64 {
    d.b.iter()
        .map(|q| d.a.iter().position(|v| v == q).unwrap_or(d.n) as i64)
        .sum()
}

fn merge_sorted(d: &Data) -> i64 {
    let mut merged = Vec::with_capacity(d.n * 2);
    let (mut i, mut j) = (0, 0);
    while i < d.n && j < d.n {
        if d.a[i] <= d.b[j] {
            merged.push(d.a[i]);
            i += 1;
        } else {
            merged.push(d.b[j]);
            j += 1;
        }
    }
    merged.extend_from_slice(&d.a[i..]);
    merged.extend_from_slice(&d.b[j..]);
    merged
        .iter()
        .enumerate()
        .map(|(i, x)| x * (1 + (i % 16) as i32))
        .sum::<i32>() as i64
}

fn unique_keys(d: &Data) -> i64 {
    let mut seen = [false; 4096];
    let mut count = 0;
    for &x in &d.a {
        let slot = &mut seen[x as usize];
        count += i64::from(!*slot);
        *slot = true;
    }
    count
}

fn inversions(d: &Data) -> i64 {
    let mut count = 0;
    for (i, &x) in d.a.iter().enumerate() {
        for &y in &d.a[i + 1..] {
            count += i32::from(x > y);
        }
    }
    i64::from(count)
}

fn kadane(d: &Data) -> i64 {
    let (mut sum, mut best) = (0, 0);
    for &x in &d.a {
        sum = (sum + x).max(0);
        best = best.max(sum);
    }
    i64::from(best)
}

fn sieve(d: &Data) -> i64 {
    let mut marked = vec![false; d.n + 1];
    let mut p = 2;
    while p * p <= d.n {
        if !marked[p] {
            for i in (p * p..=d.n).step_by(p) {
                marked[i] = true;
            }
        }
        p += 1;
    }
    marked[2..].iter().filter(|&&m| !m).count() as i64
}

fn edit_distance(d: &Data) -> i64 {
    let mut row: Vec<_> = (0..=d.n).collect();
    for (i, &x) in d.a.iter().enumerate() {
        let mut diagonal = i;
        row[0] = i + 1;
        for (j, &y) in d.b.iter().enumerate() {
            let above = row[j + 1];
            row[j + 1] = (diagonal + usize::from(x != y)).min(1 + above.min(row[j]));
            diagonal = above;
        }
    }
    row[d.n] as i64
}

fn knapsack(d: &Data) -> i64 {
    let mut best = [0; 257];
    for (&w, &v) in d.a.iter().zip(&d.b) {
        let weight = w as usize;
        for j in (weight..=256).rev() {
            best[j] = best[j].max(v + best[j - weight]);
        }
    }
    best[256] as i64
}

fn substring(d: &Data) -> i64 {
    let pattern = &d.b[..4];
    d.a.windows(4).filter(|&window| window == pattern).count() as i64
}

fn intervals(d: &Data) -> i64 {
    let (mut end, mut count) = (0, 0);
    for (&from, &to) in d.a.iter().zip(&d.b) {
        if from >= end {
            end = to;
            count += 1;
        }
    }
    count
}

fn lis(d: &Data) -> i64 {
    let mut lens = vec![1i32; d.n];
    let mut best = 0;
    for (i, &x) in d.a.iter().enumerate() {
        let mut length = 1;
        for (&y, &prev) in d.a[..i].iter().zip(&lens) {
            if y < x {
                length = length.max(1 + prev);
            }
        }
        lens[i] = length;
        best = best.max(length);
    }
    i64::from(best)
}

fn relax(d: &Data) -> i64 {
    let mut cur = d.c.clone();
    let mut next = vec![0; d.n];
    for _ in 0..6 {
        for (v, result) in next.iter_mut().enumerate() {
            let mut best = cur[v];
            for e in 4 * v..4 * v + 4 {
                best = best.min(d.b[e] + cur[d.a[e] as usize]);
            }
            *result = best;
        }
        std::mem::swap(&mut cur, &mut next);
    }
    cur.iter().sum::<i32>() as i64
}
