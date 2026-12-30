package app

import (
	"flag"
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

var storeBaseline = flag.String("store-baseline", "", "optional previous compiler for the memory store comparison")

func TestMemoryStore(t *testing.T) {
	t.Run("model", testMemoryModel)
	t.Run("races", testMemoryRaces)
	t.Run("limits", testMemoryLimits)
	t.Run("faults", testMemoryFaults)
}

func verifyMemory(t *testing.T, body string, want []string) {
	t.Helper()
	app := source(t, body)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "hp_shared_now", "hp_insert_up")
	excludeText(t, plan, "hp_memory ", "hp_get ", "hp_replace ", "hp_std_kv_")
	for _, compiler := range []string{tool(t), *storeBaseline} {
		if compiler == "" {
			continue
		}
		for _, mode := range bothModes {
			checkLines(t, execute(t, false, compiler, append([]string{"run", app}, mode...)...), want)
		}
	}
}

func testMemoryModel(t *testing.T) {
	// Continuously insert keys on both sides of existing entries.
	// Every edit has a modelled outcome and all values are read back.
	rng := rand.New(rand.NewSource(35091))
	names := []string{"", "a", "aa", "ℤ", "ω", "λ", "😀", "z", "a b", "a/b", "0"}
	for i := 0; i < 233; i++ {
		names = append(names, fmt.Sprintf("job.%05d", i))
	}
	rng.Shuffle(len(names), func(i, j int) { names[i], names[j] = names[j], names[i] })
	literals := make([]string, len(names))
	for i, v := range names {
		literals[i] = strconv.Quote(v)
	}
	const initial = 67
	values := map[string]int{}
	for i, key := range names[:initial] {
		values[key] = i
	}
	var mode, index, expected, next []int
	var want []string
	action := func(op, k, value, expect int) {
		key := names[k]
		old, found := values[key]
		reply := "absent"
		switch op {
		case 0:
			if found {
				reply = strconv.Itoa(old)
			}
		case 1:
			if found {
				reply = "conflict"
			} else {
				reply = "committed"
				values[key] = value
			}
		case 2:
			if found {
				reply = "committed"
				values[key] = value
			}
		case 3:
			ok := found && old == expect
			if ok {
				values[key] = value
			}
			reply = strconv.FormatBool(ok)
		case 4:
			if found {
				reply = "conflict"
				values[key] = value
			}
		}
		index = append(index, k)
		mode = append(mode, op)
		expected = append(expected, expect)
		next = append(next, value)
		want = append(want, reply)
	}
	for i := 0; i < 1379; i++ {
		op, k := rng.Intn(5), rng.Intn(len(names))
		expect := values[names[k]]
		if rng.Intn(2) == 0 {
			expect++
		}
		action(op, k, i+100, expect)
	}
	for i := range names {
		action(0, i, 0, 0)
	}
	var code strings.Builder
	fmt.Fprintf(&code, `names ← %s
modes ← %s
keys ← %s
expected ← %s
values ← %s
initial ← %d
`, strings.Join(literals, "‿"), ordinalStrand(mode), ordinalStrand(index), ordinalStrand(expected), ordinalStrand(next), initial)
	code.WriteString(`absent ← ⟨absent: ⟨⟩⟩
Reply answer ← (⍙ answer)[0]
⎕ db Load key ←
    reply ← ⎕ db std.storage.kv.Get key
    reply ≡ absent : "absent"
    reply.present.version
⎕ db Change edit ←
    key ← edit.key
    edit.mode = 0 : ⎕ db Load key
    edit.mode = 1 : Reply ⎕ db std.storage.kv.CompareExchange ⟨key: key, revision: absent, value: edit.value⟩
    edit.mode = 3 : (⎕ db std.storage.kv.ReplaceIf ⟨key: key, field: _.version, expected: edit.expected, value: edit.value⟩).changed
    found ← ⎕ db std.storage.kv.Read key
    found ≡ absent : "absent"
    old ← found.present
    proposal ← ⟨key: key, revision: old.revision, value: edit.value⟩
    edit.mode = 2 : Reply ⎕ db std.storage.kv.CompareExchange proposal
    ⟨changed: true⟩ ↞ ⎕ db std.storage.kv.ReplaceIf ⟨key: key, field: _.version, expected: old.value.version, value: edit.value⟩
    Reply ⎕ db std.storage.kv.CompareExchange proposal
⎕ db Replay i ←
    i = ≢ keys : ⟨⟩
    edit ← ⟨key: names[keys[i]], mode: modes[i], value: ⟨version: values[i]⟩, expected: expected[i]⟩
    answer ← ⎕ db Change edit
    log ← ⎕ std.io.console.Print answer
    ⎕ db Replay i + 1
⎕ Trial _ ←
    rows ← ↑ ⟨key: initial ↑ names, value: ↑ ⟨version: ⍳ initial⟩⟩
    db ← ⎕ std.storage.kv.Memory rows
    ⎕ db Replay 0
⎕ Trial 0
`)
	verifyMemory(t, code.String(), want)
}

func testMemoryRaces(t *testing.T) {
	verifyMemory(t, `absent ← ⟨absent: ⟨⟩⟩
Key n ← "item" , std.text.Show 53 ∣ n
⎕ db Insert n ←
    reply ← ⎕ db std.storage.kv.CompareExchange ⟨key: Key n, revision: absent, value: ⟨count: 0, owner: n⟩⟩
    ("committed" ⍙ reply).exists
⎕ db Bump n ←
    key ← Key n
    ⟨present: old⟩ ↞ ⎕ db std.storage.kv.Get key
    next ← {⍵ + 1}⌾_.count old
    ⟨changed: ok⟩ ↞ ⎕ db std.storage.kv.ReplaceIf ⟨key: key, field: _.count, expected: old.count, value: next⟩
    ¬ ok : ⎕ db Bump n
    true
⎕ db Value n ←
    ⟨present: value⟩ ↞ ⎕ db std.storage.kv.Get Key n
    value
⎕ Check _ ←
    create ← std.storage.kv.Memory []
    db ← ⎕ create
    other ← ⎕ create
    winners ← ⎕ std.task.EachBounded ⟨items: ⍳ 318, limit: 6, run: {db Insert ⍵}⟩
    bumped ← ⎕ std.task.EachBounded ⟨items: ⍳ 530, limit: 8, run: {db Bump ⍵}⟩
    rows ← ⎕ std.task.EachBounded ⟨items: ⍳ 53, limit: 4, run: {db Value ⍵}⟩
    untouched ← ⎕ other std.storage.kv.Get Key 0
    a ← ⎕ std.io.console.Print 53 = ≢ ⍸ winners
    b ← ⎕ std.io.console.Print ∧/ bumped
    c ← ⎕ std.io.console.Print ∧/ rows.count = 10
    d ← ⎕ std.io.console.Print ∧/ winners[rows.owner]
    e ← ⎕ std.io.console.Print (53 ∣ rows.owner) ≡ ⍳ 53
    ⎕ std.io.console.Print untouched ≡ absent
⎕ Check 0
`, strings.Fields("true true true true true true"))
}

func testMemoryLimits(t *testing.T) {
	verifyCells(t, `absent ← ⟨absent: ⟨⟩⟩
rejected ← ⟨rejected: ⟨⟩⟩
⎕ Check _ ←
    store ← ⎕ std.storage.kv.Memory []
    other ← ⎕ std.storage.kv.Memory []
    r ← ⎕ store std.storage.kv.CompareExchange ⟨key: "x", revision: absent, value: b"xyz"⟩
    s ← ⎕ store std.storage.kv.CompareExchange ⟨key: "a", revision: absent, value: ⟨items: [1], version: 1⟩⟩
    t ← ⎕ store std.storage.kv.CompareExchange ⟨key: "λ", revision: absent, value: 1r3⟩
    bad ← ⎕ store std.storage.kv.CompareExchange ⟨key: "y", revision: absent, value: ⊂ other⟩
    wrong ← ⎕ store std.storage.kv.CompareExchange ⟨key: "x", revision: r.committed, value: b"abcd"⟩
    another ← ⎕ other std.storage.kv.CompareExchange ⟨key: "x", revision: r.committed, value: b"abc"⟩
    edit ← ⎕ store std.storage.kv.CompareExchange ⟨key: "x", revision: r.committed, value: b"abc"⟩
    before ← ⎕ store std.storage.kv.Get "a"
    change ← ⎕ store std.storage.kv.ReplaceIf ⟨key: "a", field: _.items[0], expected: 1, value: ⟨items: [2], version: 2⟩⟩
    after ← ⎕ store std.storage.kv.Get "a"
    fresh ← ⎕ store std.storage.kv.Read "x"
    one ← ⎕ std.io.console.Print bad ≡ rejected
    two ← ⎕ std.io.console.Print wrong ≡ rejected
    three ← ⎕ std.io.console.Print another ≡ rejected
    four ← ⎕ std.io.console.Print before.present.items ≡ [1]
    five ← ⎕ std.io.console.Print after.present.items ≡ [2]
    six ← ⎕ std.io.console.Print change ≡ ⟨changed: true⟩
    seven ← ⎕ std.io.console.Print edit.committed ≡ fresh.present.revision
    ⎕ std.io.console.Print fresh.present.value ≡ b"abc"
⎕ Check 0
`, 8)
}

func testMemoryFaults(t *testing.T) {
	compareFaults(t, `x ← ⟨key: "x", value: ⟨version: 0⟩⟩
⎕ Check id ←
    db ← ⎕ std.storage.kv.Memory [x]
    id ≡ "0" : ⎕ std.storage.kv.Memory x‿x
    id ≡ "1" : ⎕ std.storage.kv.Memory x
    id ≡ "2" : ⎕ std.storage.kv.Memory [⟨key: 1, value: 0⟩]
    id ≡ "3" : ⎕ db std.storage.kv.Get 1
    id ≡ "4" : ⎕ db std.storage.kv.ReplaceIf ⟨key: "x", field: _.version, expected: 0, value: 5⟩
    id ≡ "5" : ⎕ db std.storage.kv.ReplaceIf ⟨key: "x", field: _.absent, expected: 0, value: 5⟩
    id ≡ "6" : ⎕ db std.storage.kv.ReplaceIf ⟨key: "x", field: {⍵.version}, expected: 0, value: 5⟩
    0
⎕ Main env ⇐ ⎕ Check env.argv[0]
`, 7, "")
}
