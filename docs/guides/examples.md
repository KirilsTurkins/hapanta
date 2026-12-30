# Worked examples

[Guides](README.md) · [Glyph index](../specification/30-glyphs.md) · [Evaluation order](../specification/05-evaluation-order.md)

Each Hapanta block is a complete, independent file. Save one as `example.hap` in a clean directory and run `hapanta test example.hap`. In [Files](#files), follow the run instructions instead. For a first introduction see the [tour](tour.md). For individual operations see the [glyph index](../specification/30-glyphs.md).

| Work with | Examples |
| --- | --- |
| Positions and order | [Rank changes](#a-notebook), [arrival order](#keeping-the-order-of-arrivals), [running balances](#a-running-balance) |
| Measured data | [Status bits](#reading-a-sensor-packet), [moving means](#a-numerical-vocabulary), [image and signal channels](#images-and-sound), [projection](#linear-algebra), [simulation](#a-simulation-update) |
| Structured values | [Sales and cities](#tables), [names and nested data](#text-and-recursive-data), [byte frames](#binary-messages), [state transitions](#a-state-machine) |
| Requests | [Line-oriented files](#files), [two sensor readings](#concurrency) |

For complete programs, open the [macro examples](../../tools/benchmarker/suites/macro/README.md). Follow an order through the [warehouse](../../tools/benchmarker/suites/macro/computation/README.md), trace a [transit request](../../tools/benchmarker/suites/macro/graph/README.md) or inspect a [marketplace settlement](../../tools/benchmarker/suites/macro/marketplace/README.md). Each source file has a runnable entry point and a test.

## A notebook

Which customers increased their orders? Order the results by the increase and keep the original order for ties.

```hapanta
names ← "Min"‿"Bo"‿"Rae"‿"Alex"
before ← 4‿9‿3‿5
after ← 6‿8‿8‿7

"Sort by increase, preserving ties" ⊨
    growth ← after - before
    up ← ⍸ growth > 0
    order ← up[⍒ growth[up]]
    up ≡ 0‿2‿3
    order ≡ 2‿0‿3
    names[order] ≡ "Rae"‿"Min"‿"Alex"
    growth[order] ≡ 5‿2‿2
```

The permutation is a useful result. Apply it to another column later without repeating the sort.

## Reading a sensor packet

A timestamp counts seconds since midnight. A one-byte status value reserves its two low bits for the sensor state. Split the time into columns, keep the low bits and detect the transition from state 1 to state 2. A match is marked where it starts.

```hapanta
"Read status transitions" ⊨
    seconds ← 3661
    status ← 9u8‿10u8‿1u8‿2u8‿0u8
    state ← 3u8 ∧∵ status
    state ≡ 1u8‿2u8‿1u8‿2u8‿0u8
    (24‿60‿60 ⊤ seconds) ≡ 1‿1‿1
    (⍸ 1u8‿2u8 ⍷ state) ≡ 0‿2
```

`∵` lets the ordinary flag operation work on each bit of a fixed integer. `⊤` uses the three specified radices. `⍷` keeps a flag at each original sample, so the final `⍸` returns sample positions.

## Keeping the order of arrivals

```hapanta
"The first arrival fixes the lane number" ⊨
    lane ← "A"‿"B"‿"A"‿"A"‿"C"
    items ← 3‿8‿2‿1‿7
    (∪ lane) ≡ "A"‿"B"‿"C"
    (⊐ lane) ≡ 0‿1‿0‿0‿2
    (⊒ lane) ≡ 0‿0‿1‿2‿0
    (lane (+/)⌸ items) ≡ 6‿8‿7
    (lane ⍳ "D") ≡ ⟨absent: ⟨⟩⟩
```

`⊐` gives the lane's number in order of appearance. `⊒` gives the number of earlier arrivals for that lane. These two coordinates identify one arrival even when names repeat. `⌸` reuses the same grouping rule for totals.

## A running balance

```hapanta
"Find the first overdraft" ⊨
    steps ← 5‿¯3‿¯4‿7
    balance ← +\ steps
    balance ≡ 5‿2‿¯2‿5
    ((⍸ balance < 0) std.array.At 0) ≡ ⟨found: 2⟩
    ((⍸ balance > 10) std.array.At 0) ≡ ⟨absent: ⟨⟩⟩
```

The first negative position is index 2. An absent position has a tag. There is no sentinel value to compare with the length of the input.

## A numerical vocabulary

```hapanta
Mean ← ⟦+/ ⋄ ÷ ⋄ ≢⟧
Center ← {⍵ - Mean ⍵}
Energy ← +/∘{⍵ × ⍵}
Rolling3 xs∷ℤ[·] ← Mean⍤1 3 std.array.Windows xs

"Three samples make one window" ⊨
    samples ← 2‿4‿6‿8
    (Mean samples) = 5
    (Center samples) ≡ ¯3r1‿¯1r1‿1r1‿3r1
    (Energy Center samples) = 20
    (Mean 1‿2‿4) ≡ 7r3
    (Rolling3 samples) ≡ 4r1‿6r1
    (≢ Rolling3 2‿4) = 0
    (Rolling3 ℤ[2]) ≡ ℚ[0]
```

The fork divides the sum by the count. Its direct expression is `{(+/ ⍵) ÷ ≢ ⍵}`. Both expect a nonempty vector. With only two samples, the [library window equation](../../library/packages/core/arrays/array.hap) gives a matrix of shape `0‿3`. Each potential window has three samples. There are zero windows. The answer's element form can still be established.

## Tables

What did each customer spend, including adjustments? Group three sales by customer, then attach the city from a directory stored in a different order.

```hapanta
sales ← [
    ⟨customer: "Ada", cents: 420⟩ ⋄
    ⟨customer: "Bo", cents: 200⟩ ⋄
    ⟨customer: "Ada", cents: ¯75⟩
]@[sale]

directory ← [
    ⟨id: "Bo", city: "Oslo"⟩ ⋄
    ⟨id: "Ada", city: "Prague"⟩
]@[customer]

Invoice row ← ⟨customer: row.key, cents: +/@sale row.rows.cents⟩

directory Invoices sales ⇐
    groups ← std.data.table.GroupBy ⟨rows: sales, key: _.customer⟩
    totals ← Invoice¨ groups
    ⟨joined: pairs⟩ ↞ std.data.table.Join ⟨
        rows: totals, key: _.customer, lookup: directory, by: _.id,
        duplicates: "reject", missing: "reject"
    ⟩
    ⟨invoices: pairs⟩

"Invoice totals retain names, key order and empty forms" ⊨
    ⟨invoices: pairs⟩ ↞ directory Invoices sales
    pairs.left.cents ≡ (345‿200)@[group]
    pairs.right.city ≡ ("Prague"‿"Oslo")@[group]
    ⟨invoices: empty⟩ ↞ directory Invoices 0 ↑ sales
    empty ≡ 0 ↑ pairs
```

`GroupBy` produces scalar group records in first-seen key order on a fresh `group` axis. The first group keeps Ada's two rows, 420 and ¯75, on `sale`. The second keeps Bo's one row. Reducing the cents gives 345 and 200. No padding is needed.

`Join` preserves the left axis and order. The right-hand rows happen to be reversed. A missing key or duplicate lookup key returns a tagged problem. `↞` forwards that problem before any invoice result is constructed. Matching rows by position would have attached the wrong city to both customers. See [table contracts](../library/catalog/arrays.md) for the available policies.

## Images and sound

```hapanta
Luma rgb∷ℤ[channel:3] ⇐
    weights ← (299‿587‿114)@[channel]
    (+/@channel rgb × weights) ÷ 1000

"Three colours leave two image axes" ⊨
    strip ← [[255‿0‿0 ⋄ 0‿255‿0 ⋄ 0‿0‿255]]@[y,x,channel]
    (Luma strip) ≡ [76.245‿149.685‿29.07]@[y,x]
    (Luma ℤ[frame:60,y:720,x:1280,channel:3]) ≡ ℚ[frame:60,y:720,x:1280]
```

The author wrote one formula for a triple of channel samples. The same equation takes one triple, a row of pixels or a sequence of images. This example chooses an exact weighted sum. A signal pipeline can choose a particular floating-point form instead.

```hapanta
Mono pair∷f32[channel:2] ⇐ (+/@channel pair) ÷ 2f32

"Only the channel axis disappears" ⊨
    (Mono f32[time:48000,channel:2]) ≡ f32[time:48000]
    (Mono f32[mic:6,channel:2,time:1024]) ≡ f32[mic:6,time:1024]
```

The ordered channel sum is local to one pair. A mono vector is a different input form. It cannot accidentally be interpreted as a stereo signal merely because a recording contains two time samples.

## Linear algebra

A classic inner product can use ordinary positional arrays. Give the boundary names when the correct axes matter.

```hapanta
"Contract k in both operands" ⊨
    x ← [1‿2‿3 ⋄ 4‿5‿6]@[row,k]
    w ← [10‿0 ⋄ 0‿10 ⋄ 1‿1]@[k,col]
    (x +.× w) ≡ [13‿23 ⋄ 46‿56]@[row,col]
```

The `k` axis disappears. A shared `batch` axis requires one multiplication per batch, so give the public equation a matrix cell on each side.

```hapanta
f32[row:m,k:n] Project f32[k:n,col:p] ⊨ f32[row:m,col:p]
a∷f32[row:m,k:n] Project b∷f32[k:n,col:p] ⇐ a +.× b

"A shared matrix and a batch of matrices" ⊨
    x ← f32[batch:64,row:2,k:3]
    (x Project f32[k:3,col:2]) ≡ f32[batch:64,row:2,col:2]
    (x Project f32[batch:64,k:3,col:2]) ≡ f32[batch:64,row:2,col:2]
```

The first query shares one right matrix across all 64 inputs. The second pairs each input with its own matrix. The law for two matrices covers both. If the right matrix declares four positions on `k`, the call fails the shared `n` constraint.

The [projection fixture](../../compiler/tests/regression/numerics.hap) now runs through the [native matrix backend](../../compiler/x64/matrix.cpp). Independent columns can occupy different lanes. The [compiled schedule](../implementation/simd.md) preserves the order of the products along `k`, even when the column count leaves a partial final vector.

## A simulation update

A game or simulator advances a moving body using a scalar duration and a three-coordinate velocity. Durations are seconds, coordinates metres and velocities metres per second.

```hapanta
vector ← f32[axis:3]
body ← ⟨position: vector, velocity: vector⟩

dt∷f32 Advance p∷body ⇐
    move ← dt × p.velocity
    {⍵ + move}⌾_.position p

p ← ⟨
    position: (0f32‿1f32‿2f32)@[axis],
    velocity: (2f32‿0f32‿¯4f32)@[axis]
⟩

"Motion changes only position" ⊨
    next ← 0.5f32 Advance p
    next.position ≡ (1f32‿1f32‿0f32)@[axis]
    next.velocity ≡ p.velocity
    (f32 Advance body[entity:50000]) ≡ body[entity:50000]
```

Each body advances independently. The [structural update](../specification/15-selection.md) returns a body with the new position. Contacts between two bodies require an explicit set of interactions. A renderer can use the entire resulting position array, of form `f32[entity:50000,axis:3]`, as one request argument.

## Text and recursive data

```hapanta
Initials name∷text ⇐
    words ← std.text.Words std.text.Trim name
    0 = ≢ words : ""
    First word ← (std.text.Graphemes word)[0]
    "" std.text.Join First¨ words

"Use the first grapheme of every word" ⊨
    (Initials "  Ada  Lovelace ") ≡ "AL"
    (Initials "Ada Lovelace"‿"Bo") ≡ "AL"‿"B"
    (Initials "    ") ≡ ""
```

`Words` splits on whitespace and excludes empty words. Each initial comes from the first grapheme of one word. The explicit empty case handles a name made entirely of spaces. With no words to visit, a map would have to predict `First` on a form. Splitting a word into graphemes depends on its contents. Applying the same equation to a vector produces a vector of initials.

For nested expressions, keep the constructors separate from the evaluator. Here each node is a one-field record. Recursive calls consume strictly smaller subtrees. Division by zero returns a tag that a parent can propagate.

```hapanta
Eval ⟨number: n⟩ ← ⟨value: n ÷ 1⟩
Eval ⟨plus: p⟩ ←
    ⟨value: a⟩ ↞ Eval p.left
    ⟨value: b⟩ ↞ Eval p.right
    ⟨value: a + b⟩
Eval ⟨ratio: p⟩ ←
    ⟨value: a⟩ ↞ Eval p.left
    ⟨value: b⟩ ↞ Eval p.right
    b = 0 : ⟨zero: ⟨⟩⟩
    ⟨value: a ÷ b⟩

Number n ← ⟨number: n⟩
a Plus b ← ⟨plus: ⟨left: a, right: b⟩⟩
a Ratio b ← ⟨ratio: ⟨left: a, right: b⟩⟩

"A nested zero divisor reaches the outer call" ⊨
    five ← (Number 2) Plus Number 3
    (Eval five Ratio Number 4) ≡ ⟨value: 5r4⟩
    (Eval five Plus (five Ratio Number 0)) ≡ ⟨zero: ⟨⟩⟩
```

## Binary messages

A message starts with the bytes for HP, then a two-byte unsigned length in big-endian order and exactly that many payload bytes. The guard checks length before either index is read.

```hapanta
Payload bytes∷u8[·] ⇐
    n ← ≢ bytes
    n < 4 : ⟨short: n⟩
    ¬ bytes[0…2] ≡ b"HP" : ⟨unknown: ⟨⟩⟩
    high ← ⊥ bytes[2]
    low ← ⊥ bytes[3]
    size ← low + 256 × high
    actual ← n - 4
    actual ≠ size : ⟨wrongSize: ⟨expected: size, actual: actual⟩⟩
    ⟨payload: bytes[4…n]⟩

"Check the header before taking a payload" ⊨
    frame ← 72u8‿80u8‿0u8‿3u8‿65u8‿66u8‿67u8
    (Payload frame) ≡ ⟨payload: b"ABC"⟩
    (Payload frame[0…6]) ≡ ⟨wrongSize: ⟨expected: 3, actual: 2⟩⟩
    (Payload b"HP") ≡ ⟨short: 2⟩
```

The calculation widens before multiplying. The record's payload length depends on the data. A stream of differently sized packets can produce a stream of such answers without manufacturing a rectangular matrix.

## A state machine

A transition is a dyad selected by both the state and the command. The specific equations are disjoint. The last equation states the response for all remaining pairs.

```hapanta
shut ← ⟨shut: ⟨⟩⟩
opened ← ⟨opened: ⟨⟩⟩
locked ← ⟨locked: ⟨⟩⟩

⟨shut: _⟩ Step ⟨push: _⟩ ← ⟨next: opened⟩
⟨opened: _⟩ Step ⟨close: _⟩ ← ⟨next: shut⟩
⟨shut: _⟩ Step ⟨lock: _⟩ ← ⟨next: locked⟩
⟨locked: _⟩ Step ⟨unlock: _⟩ ← ⟨next: shut⟩
…state Step …command ← ⟨denied: ⟨state: state, command: command⟩⟩

"A locked door stays locked" ⊨
    push ← ⟨push: ⟨⟩⟩
    ⟨denied: refused⟩ ↞ locked Step push
    refused.state ≡ locked
    refused.command ≡ push
```

An interface can display the refusal in the user's language without parsing an error message. For a state machine that must handle every future command deliberately, leave out the residual and use a closed command form. A new command then requires an explicit equation.

## Files

Save the following program as `total.hap`. It totals signed integers in a file named `input`. A blank line is invalid. The `Report` request can be reused with a different sink. `Main` connects it to standard output and chooses the exit status.

```hapanta
s Add ⟨number: n⟩ ← ⟨continue: s.sum + n⟩
s Add ⟨invalid: _⟩ ← ⟨stop: ⟨badLine: s.number⟩⟩

Accumulate ⟨state: total, item: line⟩ ←
    parsed ← ℤ std.math.number.Parse std.text.Trim line.text
    ⟨sum: total, number: line.number⟩ Add parsed

⎕ Total input ←
    ⎕ input std.task.stream.FoldUntil ⟨initial: 0, step: Accumulate⟩

⎕ Report env ⇐
    ⟨finished: sum⟩ ↞ ⎕ env.files std.io.WithLines ⟨path: env.path, run: Total⟩
    ⎕ env.out std.io.WriteLine std.text.Show sum

Exit ⟨badLine: _⟩ ← 2
Exit ⟨written: _⟩ ← 0
Exit …other ← other

⎕ Main env ⇐
    reply ← ⎕ Report ⟨path: "input", files: env.files, out: env.stdout⟩
    Exit reply
```

In an empty working directory with `total.hap`, create three input lines. Use ASCII to keep the first line free of a byte order mark.

```powershell
Set-Content -LiteralPath input -Encoding ascii -Value '12','-4','7'
hapanta run total.hap --grant "files=read:$PWD" --grant stdout
$LASTEXITCODE
```

Expect one line containing `15` followed by status 0. Change the second line to `oops`. The reducer returns `⟨badLine: 2⟩`, `Report` passes it through, and the process returns 2 with no partial output. Empty input writes zero. The parser accepts an ordinary minus sign in input text independently of the source notation for negative literals.

`WithLines` supplies a scoped stream and closes it before returning. `FoldUntil` gives each step its state and a line with text and a one-based number. `⟨continue: state⟩` advances, `⟨stop: answer⟩` returns that answer unchanged, and end of input gives `⟨finished: state⟩`. The [failure trace](../library/maintainers/trials.md#a-file-total-with-no-hidden-effects) covers read, close and write failures.

## Concurrency

Two sensors return samples with an origin and interval. Compare their frames before appending the sample-wise maximum to a log.

```hapanta
⎕ sensors RecordPeak log ⇐
    North ← sensors.north
    South ← sensors.south
    pair ← ⎕ std.task.Both ⟨north: North ⟨⟩, south: South ⟨⟩⟩
    ⟨complete: readings⟩ ↞ pair

    a ← readings.north
    b ← readings.south
    a.origin ≠ b.origin : ⟨unsynced: ⟨⟩⟩
    a.interval ≠ b.interval : ⟨unsynced: ⟨⟩⟩
    (≢ a.samples) ≠ ≢ b.samples : ⟨unsynced: ⟨⟩⟩

    peaks ← a.samples ⌈ b.samples
    Append ← log.append
    ⎕ Append ⟨origin: a.origin, interval: a.interval, samples: peaks⟩

⎕ North _ ← ⟨read: ⟨origin: 10, interval: 2, samples: 1‿4‿7⟩⟩
⎕ South _ ← ⟨read: ⟨origin: 10, interval: 2, samples: 2‿3‿8⟩⟩
⎕ Late _ ← ⟨read: ⟨origin: 12, interval: 2, samples: 2‿3‿8⟩⟩
⎕ Save entry ← ⟨saved: entry.samples⟩

"Only synchronized inputs reach the log" ⊨
    log ← ⟨append: Save⟩
    pair ← ⟨north: North, south: South⟩
    late ← ⟨north: North, south: Late⟩
    (⎕ pair RecordPeak log) ≡ ⟨saved: 2‿4‿8⟩
    (⎕ late RecordPeak log) ≡ ⟨unsynced: ⟨⟩⟩
```

Each sensor supplies a request with unit input. [Both](../../library/packages/concurrency/tasks/task.hap) waits for both tasks. Two `read` replies produce `⟨complete: readings⟩` under the original keys. If either reply lacks that tag, `failed` carries both replies. The guards compare the origin, interval and sample count before taking the pointwise maximum. The stand-in `Save` exposes exactly the values that would be appended.

## Reusing an application rule

In the [marketplace](../../tools/benchmarker/suites/macro/marketplace/marketplace.hap), `CheckoutFor` accepts a payment verb and returns a checkout verb. `SampleClose` supplies a local till. The [benchmark driver](../../tools/benchmarker/drivers/worker.hap) supplies the [ledger](../../tools/benchmarker/suites/macro/database/database.hap) through `MarketplaceFor`. Both paths apply the same duplicate detection, refund and invoice rules. Follow the [eight requests](../../tools/benchmarker/suites/macro/marketplace/README.md#worked-example) and predict the receipt for each before running the file.

In the [backend starter](starters/README.md#follow-an-update), the live server and the in-process tests both pass their own database and identity provider to the same service.
