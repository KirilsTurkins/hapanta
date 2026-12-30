package app

import (
	"fmt"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
)

const serviceSource = `
messages ← ⟨client: ℤ[·], type: ℤ[·], size: ℤ[·]⟩
Read bytes ←
    raw ← ⊥ bytes
    p ← 5 × ⍳ ⌊ (≢ raw) ÷ 5
    ⟨client: raw[p], type: raw[3 + p], size: raw[p + 1]⟩

log∷messages Count client ←
    indices ← ⍸ log.client = client
    created ← indices[⍸ log.type[indices] = 5]
    sizes ← log.size[created]
    Serve task ←
        Next job ←
            s ← job.record
            (job.have = 0) ∨ s.waiting = 0 : s
            need ← sizes[s.cursor] - s.part
            portion ← need ⌊ job.have
            Move entry ←
                need = portion : entry ∪ ⟨cursor: entry.cursor + 1, part: 0⟩
                entry ∪ ⟨part: entry.part + portion⟩
            Acc t ←
                task.drop : t ∪ ⟨lost: t.lost + portion⟩
                delay ← portion × task.time - created[s.cursor]
                t ∪ ⟨free: t.free - portion, given: t.given + portion, count: t.count + 1, delay: t.delay + delay⟩
            update ← Acc Move s ∪ ⟨waiting: s.waiting - portion⟩
            Next ⟨record: update, have: job.have - portion⟩
        Next task
    s Step i ←
        code ← log.type[i]
        n ← log.size[i]
        code = 9 : Serve ⟨record: s, have: n, time: i, drop: true⟩
        Change state ←
            code = 3 : state ∪ ⟨free: state.free + n⟩
            state ∪ ⟨waiting: state.waiting + n, created: state.created + 1⟩
        ready ← Change s
        Serve ⟨record: ready, have: ready.free, time: i, drop: false⟩
    start ← ⟨cursor: 0, part: 0, waiting: 0, free: 4, created: 0, lost: 0, given: 0, count: 0, delay: 0⟩
    a ← start Step/ indices
    row ← client‿a.cursor‿a.part‿a.waiting‿a.free‿a.created‿a.lost‿a.given‿a.count‿a.delay
    "/" std.text.Join ⍕¨ row

Stats bytes ←
    log ← Read bytes
    Row id ← log Count id
    ⊤ "[" , ("|" std.text.Join Row¨ ⍳ 5) , "]"

`

type lineItem struct{ at, size int }
type serviceQueue struct {
	items                                           []lineItem
	cursor, used, free, waiting, lost, given, count int
	delay                                           int64
}

func (q *serviceQueue) apply(i, op, n int) {
	drop := op == 9
	switch op {
	case 3:
		q.free += n
	case 5:
		q.items = append(q.items, lineItem{i, n})
		q.waiting += n
	}
	if !drop {
		n = q.free
	}
	for q.waiting > 0 && n > 0 {
		x := q.items[q.cursor]
		amount := min(n, x.size-q.used)
		n -= amount
		q.waiting -= amount
		q.used += amount
		if q.used == x.size {
			q.cursor++
			q.used = 0
		}
		if drop {
			q.lost += amount
			continue
		}
		q.free -= amount
		q.given += amount
		q.count++
		q.delay += int64(amount) * int64(i-x.at)
	}
}
func TestQueueProof(t *testing.T) {
	env := installed(t)
	program := serviceSource + loadOctetFiles + `
⎕ Main env ⇐
    data ← ⎕ env.files Contents "events"
    ⟨decoded: answer⟩ ↞ std.text.FromUtf8 Stats data
    ⎕ std.io.console.Print answer
`
	src := env.write(t, program)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Stats  ordered FIFO consumption")
	folder := t.TempDir()
	grant := "files=read:" + folder
	bins := []string{env.build(t, src, "native", "--grant", grant), env.build(t, src, "reference", "--no-opt", "--grant", grant)}
	type variant struct {
		exe       string
		translate [256]byte
	}
	var dense []variant
	for _, codes := range [][3]byte{{0, 1, 2}, {19, 18, 17}} {
		code := func(i int) string { return fmt.Sprint(codes[i]) }
		alternate := strings.NewReplacer("log.type[indices] = 5", "log.type[indices] = "+code(1),
			"code = 3", "code = "+code(0), "code = 9", "code = "+code(2)).Replace(program)
		path := env.write(t, alternate)
		requireText(t, env.compiler(t, "explain", path, "--ir"), "Stats  ordered FIFO consumption")
		v := variant{exe: env.build(t, path, "dense"+code(0), "--grant", grant)}
		v.translate[3], v.translate[5], v.translate[9] = codes[0], codes[1], codes[2]
		dense = append(dense, v)
	}
	rng := rand.New(rand.NewSource(73431))
	for _, n := range []int{0, 1, 2, 6, 9, 15, 32, 63, 128, 255, 1553, 1705, 12000, 150003} {
		var groups [5]serviceQueue
		for i := range groups {
			groups[i].free = 4
		}
		var events []byte
		for i := range n {
			k := rng.Intn(7)
			operation := []int{3, 5, 5, 3, 9}[rng.Intn(5)]
			size := rng.Intn(255) + 1
			if n == 1553 {
				// First all queues grow, then all become empty before
				// several blocks of alternating immediate service.
				k, size = i%len(groups), 37
				operation = 5
				if i >= 514 && (i < 1040 || i%2 == 0) {
					operation = 3
					size = 41
				}
			} else if n == 150003 {
				// Build a reserve, serve more than 65535 requests at
				// arrival, then alternate quick and queued transitions.
				k, size = 1, 255
				operation = []int{3, 5}[i%2]
				if i >= 149940 {
					operation = []int{5, 5, 9, 3, 3, 3}[i%6]
					size = 170
				}
			} else if n == 12000 {
				k = 1
				operation = 5
				if i >= n/2 {
					operation = 3
				}
				size = 255
			} else if i < 6 {
				k = 3
				operation = []int{5, 5, 5, 3, 9, 3}[i]
				size = []int{7, 6, 1, 5, 2, 30}[i]
			}
			if n == 32 && i == 12 {
				k, operation, size = 3, 5, 0
			}
			if n == 63 && i%4 == 0 && operation != 5 {
				size = 0
			}
			if k < len(groups) {
				groups[k].apply(i, operation, size)
			}
			events = append(events, byte(k), byte(size), 177, byte(operation), 143)
		}
		// Exclude the incomplete final event from the dispatch.
		events = append(events, 1, 23, 99, 5)
		save(t, filepath.Join(folder, "events"), string(events))
		var rows []string
		for i, q := range groups {
			rows = append(rows, fmt.Sprintf("%d/%d/%d/%d/%d/%d/%d/%d/%d/%d", i, q.cursor, q.used, q.waiting, q.free, len(q.items), q.lost, q.given, q.count, q.delay))
		}
		selected := bins
		if n > 300 {
			selected = bins[:1]
		}
		want := "[" + strings.Join(rows, "|") + "]"
		for _, exe := range selected {
			env.success(t, exe, "", want)
		}
		for _, variant := range dense {
			translated := append([]byte(nil), events...)
			for i := 3; i < len(events); i += 5 {
				translated[i] = variant.translate[events[i]]
			}
			save(t, filepath.Join(folder, "events"), string(translated))
			env.success(t, variant.exe, "", want)
		}
	}
	for _, change := range [][2]string{
		{"t.count + 1", "t.count + 2"},
		{"indices ← ⍸", "force ← log.size[client]\n    indices ← ⍸"},
		{"task.time - created[s.cursor]", "task.time + created[s.cursor]"},
		{"s.waiting - portion", "s.waiting + portion"},
		{"need ⌊ job.have", "need ⌈ job.have"},
		{"entry.cursor + 1", "entry.cursor + 2"},
		{"t.lost + portion", "t.lost + 1"},
		{"part: 0, waiting: 0", "part: 1, waiting: 0"},
	} {
		changed := strings.Replace(program, change[0], change[1], 1)
		if changed == program {
			t.Fatal("missing mutation", change[0])
		}
		other := env.write(t, changed)
		excludeText(t, env.compiler(t, "explain", other, "--ir"), "ordered FIFO consumption")
	}
}
