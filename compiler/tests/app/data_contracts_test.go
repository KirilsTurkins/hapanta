package app

import (
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Enumerate all mask layouts through width six. The ranking oracle counts
// strict predecessors without using an ordering permutation or a grade.
func testDataWindows(t *testing.T) {
	const runner = `input ← ⟨bits: flag[obs:n], values: ℤ[obs:n], scaled: ℤ[·]⟩
Evaluate line ←
    ⟨decoded: d⟩ ↞ input std.formats.json.Decode std.text.Utf8 line
    mask ← std.array.mask.WithMask ⟨valid: d.bits, items: d.values⟩
    back ← std.data.missing.BackwardFill mask
    front ← std.data.missing.ForwardFill mask
    linear ← std.data.missing.Interpolate mask
    (≢ d.scaled) ≠ ≢ linear.items : "interpolation length"
    ∨/ d.scaled ≠ 60 × , linear.items : "interpolation values"
    result ← ⟨back: back.items, dense: std.data.window.DenseRank d.values, front: front.items, rank: std.data.window.Rank d.values⟩
    (std.text.FromUtf8 std.formats.json.Encode result).decoded
`
	var cases, want []string
	for n := 0; n <= 6; n++ {
		for m := 0; m < 1<<n; m++ {
			bits, values := make([]bool, n), make([]int, n)
			for i := range values {
				bits[i] = m&(1<<i) != 0
				values[i] = (7*i+m)%4 - 2
			}
			front, back := []int{}, []int{}
			ranks, dense := make([]int, n), make([]int, n)
			for i, v := range values {
				seen := map[int]bool{}
				ranks[i] = 1
				for _, x := range values {
					if x < v {
						ranks[i]++
						seen[x] = true
					}
				}
				dense[i] = len(seen) + 1
				for j := i; j >= 0; j-- {
					if bits[j] {
						front = append(front, values[j])
						break
					}
				}
				for j := i; j < n; j++ {
					if bits[j] {
						back = append(back, values[j])
						break
					}
				}
			}
			// A gap can span at most five steps. Use their least common
			// multiple to compare every interpolated value exactly.
			scaled := []int{}
			for i, hit := range bits {
				if !hit {
					continue
				}
				scaled = append(scaled, 60*values[i])
				j := i + 1
				for j < n && !bits[j] {
					j++
				}
				if j < n {
					for k := i + 1; k < j; k++ {
						scaled = append(scaled, 60*((j-k)*values[i]+(k-i)*values[j])/(j-i))
					}
				}
			}
			cases = append(cases, workflowJSON(t, map[string]any{"bits": bits, "values": values, "scaled": scaled}))
			want = append(want, workflowJSON(t, map[string]any{"back": back, "dense": dense, "front": front, "rank": ranks}))
		}
	}
	checkLineApplication(t, runner, cases, want)
	t.Logf("%d mask and ordering cases", len(cases))
}

// Construct independent network-order UUID layouts and compare every
// formatted digit as well as the decoded time on both compiler paths.
func testDataUUID(t *testing.T) {
	const runner = `input ← ⟨ms: ℤ, random: text, seq: ℤ, ticks: ℤ⟩
Evaluate line ←
    ⟨decoded: d⟩ ↞ input std.formats.json.Decode std.text.Utf8 line
    raw ← (std.bytes.Unhex d.random).bytes
    spec ← ⟨ticks: d.ticks, sequence: d.seq, node: 6 ↑ raw⟩
    a ← (std.data.uuid.V1 spec).uuid
    b ← (std.data.uuid.V6 spec).uuid
    c ← (d.ms std.data.uuid.V7 (10 ↑ raw)).uuid
    Render bytes ← std.data.uuid.Format bytes
    (std.data.uuid.Timestamp a).ticks ≠ d.ticks : "V1 clock"
    (std.data.uuid.Timestamp b).ticks ≠ d.ticks : "V6 clock"
    (std.data.uuid.Timestamp c).milliseconds ≠ d.ms : "V7 clock"
    (std.data.uuid.Parse Render c).uuid ≢ c : "round trip"
    "|" std.text.Join (Render a)‿(Render b)‿(Render c)‿(Render (std.data.uuid.V4 raw).uuid)‿(Render (std.data.uuid.V8 raw).uuid)
`
	rng := rand.New(rand.NewSource(9562))
	var cases, want []string
	for i := 0; i < 64; i++ {
		ticks, ms, seq := rng.Uint64()>>4, rng.Uint64()>>16, rng.Uint32()>>18
		var raw [16]byte
		rng.Read(raw[:])
		if i == 0 {
			ticks, ms, seq = 0, 0, 0
		}
		if i == 1 {
			ticks, ms, seq = 1<<60-1, 1<<48-1, 1<<14-1
		}
		var a, b, c [16]byte
		binary.BigEndian.PutUint32(a[:], uint32(ticks))
		binary.BigEndian.PutUint16(a[4:], uint16(ticks>>32))
		binary.BigEndian.PutUint16(a[6:], uint16(ticks>>48))
		binary.BigEndian.PutUint64(b[:], (ticks>>12)<<16|ticks&4095)
		binary.BigEndian.PutUint16(a[8:], uint16(seq))
		copy(a[10:], raw[:6])
		copy(b[8:], a[8:])
		binary.BigEndian.PutUint64(c[:], ms<<16)
		copy(c[6:], raw[:10])
		render := func(v byte, x [16]byte) string {
			x[6] = x[6]&15 | v<<4
			x[8] = x[8]&63 | 128
			return fmt.Sprintf("%x-%x-%x-%x-%x", x[:4], x[4:6], x[6:8], x[8:10], x[10:])
		}
		cases = append(cases, workflowJSON(t, map[string]any{"ticks": ticks, "ms": ms, "seq": seq, "random": hex.EncodeToString(raw[:])}))
		want = append(want, strings.Join([]string{render(1, a), render(6, b), render(7, c), render(4, raw), render(8, raw)}, "|"))
	}
	checkLineApplication(t, runner, cases, want)
	t.Logf("%d independent UUID layouts", len(cases)*5)
}

// Apply a regular filter and page a partitioned ledger. The oracle builds
// a flat ledger with a nested loop, then clips it in one step.
func testDataPages(t *testing.T) {
	const runner = `input ← ⟨keep: ℤ, limit: ℤ, offset: ℤ⟩
rows ← std.data.table.FromColumns ⟨team: 2‿1‿3‿2‿2‿3‿1‿3, amount: 10‿11‿12‿13‿14‿15‿16‿17⟩
parts ← std.data.dataset.Partition ⟨rows: rows, key: _.team⟩
Load x ← ⟨rows: x⟩
Even x ← x.amount[0 = 2 ∣ x.amount]
stage ← std.data.pipeline.Stage ⟨name: "even", apply: Even⟩
Evaluate line ←
    ⟨decoded: q⟩ ↞ input std.formats.json.Decode std.text.Utf8 line
    Keep k ← k ≥ q.keep
    spec ← q ∪ ⟨load: Load, stages: [stage], parts: parts, keep: Keep⟩
    ⟨plan: plan⟩ ↞ std.data.query.Plan spec
    ⟨batches: batches⟩ ↞ std.data.query.Execute plan
    (std.text.FromUtf8 std.formats.json.Encode std.data.table.Flatten batches).decoded
`
	var cases, want []string
	for k := 1; k <= 4; k++ {
		var ledger []int
		for _, team := range []int{2, 1, 3} {
			for i, v := range []int{2, 1, 3, 2, 2, 3, 1, 3} {
				if team >= k && v == team && i%2 == 0 {
					ledger = append(ledger, 10+i)
				}
			}
		}
		for offset := 0; offset <= 5; offset++ {
			for limit := 0; limit <= 5; limit++ {
				start := min(offset, len(ledger))
				page := append([]int{}, ledger[start:min(len(ledger), start+limit)]...)
				cases = append(cases, workflowJSON(t, map[string]int{"keep": k, "limit": limit, "offset": offset}))
				want = append(want, workflowJSON(t, page))
			}
		}
	}
	checkLineApplication(t, runner, cases, want)
	t.Logf("%d partition pages", len(cases))
}

// Keep a client token independent of event time. The update must preserve
// the token and a failed timestamp must leave the ledger unchanged.
func testDataReceipts(t *testing.T) {
	env := installed(t)
	src := env.write(t, `⎕ source Receipt input ←
    ⟨uuid: event⟩ ↞ ⎕ source std.data.uuid.NewV7 input.at
    ⟨receipt: ⟨client: input.client, event: std.data.uuid.Format event⟩⟩

⎕ Main env ⇐
    ⟨uuid: client⟩ ↞ ⎕ env.entropy std.data.uuid.NewV4 ⟨⟩
    token ← std.data.uuid.Format client
    first ← ⟨client: token, at: 0⟩
    last ← first ∪ ⟨at: 281474976710655⟩
    ⟨receipt: a⟩ ↞ ⎕ env.entropy Receipt first
    ⟨receipt: b⟩ ↞ ⎕ env.entropy Receipt last
    rejected ← ⎕ env.entropy Receipt (first ∪ ⟨at: ¯1⟩)
    rejected ≢ ⟨invalid: ⟨⟩⟩ : 1
    ledger ← a‿b
    (≢ std.data.table.DistinctBy ⟨rows: ledger, key: _.client⟩) ≠ 1 : 2
    (std.data.table.OrderBy ⟨rows: (⌽ ledger), key: _.event⟩) ≢ ledger : 3
    (std.data.uuid.Version (std.data.uuid.Parse b.client).uuid) ≠ 4 : 4
    (std.data.uuid.Timestamp (std.data.uuid.Parse a.event).uuid).milliseconds ≠ first.at : 5
    (std.data.uuid.Timestamp (std.data.uuid.Parse b.event).uuid).milliseconds ≠ last.at : 6
    0
`)
	for i, flags := range bothModes {
		exe := env.build(t, src, fmt.Sprintf("receipt%d", i), append([]string{"--grant", "entropy"}, flags...)...)
		env.success(t, exe, "", "")
	}
}
