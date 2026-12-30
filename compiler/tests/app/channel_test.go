package app

import (
	"flag"
	"fmt"
	"math/rand"
	"strconv"
	"testing"
)

var channelBaseline = flag.String("channel-baseline", "", "optional previous compiler for checking channel behavior")

func TestChannel(t *testing.T) {
	t.Run("model", testChannelModel)
	t.Run("races", testChannelRaces)
	t.Run("limits", testChannelLimits)
	t.Run("messages", testChannelMessages)
}

func verifyChannel(t *testing.T, body string, want []string, flags ...string) {
	t.Helper()
	app := source(t, body)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "hp_std_scope_Bracket")
	excludeText(t, plan, "hp_std_channel_")
	for _, compiler := range []string{tool(t), *channelBaseline} {
		if compiler == "" {
			continue
		}
		for _, mode := range bothModes {
			args := append([]string{"run", app}, flags...)
			checkLines(t, execute(t, false, compiler, append(args, mode...)...), want)
		}
	}
}

func testChannelModel(t *testing.T) {
	// Construct a legal nonblocking trace independently of the library.
	// Repeated fills and partial drains exercise both sides of each run.
	rng := rand.New(rand.NewSource(3619))
	const capacity = 1033
	var actions, expected, pending []int
	send := func() {
		n := rng.Intn(10000) + 1
		actions = append(actions, n)
		pending = append(pending, n)
	}
	receive := func() {
		actions = append(actions, 0)
		expected = append(expected, pending[0])
		pending = pending[1:]
	}
	for range capacity {
		send()
	}
	for j := 0; j < 3200; j++ {
		if len(pending) > 0 && (len(pending) == capacity || rng.Intn(100) < 64) {
			receive()
		} else {
			send()
		}
	}
	count := len(expected) + len(pending)
	for len(pending) > 0 {
		expected = append(expected, pending[0])
		pending = pending[1:]
	}
	app := fmt.Sprintf(`steps ← %s
⎕ q Apply action ←
    action ≠ 0 : ⎕ q std.task.channel.Send action
    ⟨item: item⟩ ↞ ⎕ q std.task.channel.Receive ⟨⟩
    ⎕ std.io.console.Print item
⎕ q Run i ←
    i = ≢ steps : ⟨⟩
    done ← ⎕ q Apply steps[i]
    ⎕ q Run i + 1
⎕ q Drain count ←
    next ← ⎕ q std.task.channel.Receive ⟨⟩
    next ≡ ⟨closed: ⟨⟩⟩ : count
    done ← ⎕ std.io.console.Print next.item
    ⎕ q Drain count + 1
⎕ Check q ←
    trace ← ⎕ q Run 0
    closed ← ⎕ q std.task.channel.Close ⟨⟩
    again ← ⎕ q std.task.channel.Close ⟨⟩
    refused ← ⎕ q std.task.channel.Send "after close"
    left ← ⎕ q Drain 0
    empty ← ⎕ q std.task.channel.Receive ⟨⟩
    (closed ≡ ⟨closed: ⟨⟩⟩) ∧ (again ≡ closed) ∧ (refused ≡ closed) ∧ (empty ≡ closed) ∧ left = %d
report ← ⎕ std.task.channel.WithChannel ⟨capacity: %d, run: Check⟩
⎕ std.io.console.Print report
`, ordinalStrand(actions), count-(len(actions)-count), capacity)
	var want []string
	for _, x := range expected {
		want = append(want, strconv.Itoa(x))
	}
	verifyChannel(t, app, append(want, "true"))
}

func testChannelRaces(t *testing.T) {
	verifyChannel(t, `⎕ q Put i ←
    i = 257 : true
    reply ← ⎕ q std.task.channel.Send i
    reply ≢ ⟨sent: ⟨⟩⟩ : false
    ⎕ q Put i + 1
⎕ q Get i ←
    i = 257 : true
    reply ← ⎕ q std.task.channel.Receive ⟨⟩
    reply ≢ ⟨item: i⟩ : false
    ⎕ q Get i + 1
⎕ One q ←
    checks ← ⎕ std.task.All [(q Put 0) ⋄ (q Get 0)]
    ∧/ checks
⎕ q Fill n ←
    replies ← ⎕ std.task.EachBounded ⟨items: ⍳ n, run: {q std.task.channel.Send ⍵}, limit: 6⟩
    n = ≢ replies
⎕ q Empty n ←
    replies ← ⎕ std.task.EachBounded ⟨items: ⍳ n, run: {q std.task.channel.Receive ⟨⟩}, limit: 6⟩
    items ← replies.item
    items[⍋ items] ≡ ⍳ n
⎕ Many q ←
    answers ← ⎕ std.task.All [(q Fill 513) ⋄ (q Empty 513)]
    ∧/ answers
⎕ q Send _ ←
    reply ← ⎕ q std.task.channel.Send 2
    reply ≡ ⟨closed: ⟨⟩⟩
⎕ q Stop _ ←
    reply ← ⎕ q std.task.channel.Close ⟨⟩
    reply ≡ ⟨closed: ⟨⟩⟩
⎕ q Read _ ←
    reply ← ⎕ q std.task.channel.Receive ⟨⟩
    reply ≡ ⟨closed: ⟨⟩⟩
⎕ Producers q ←
    first ← ⎕ q std.task.channel.Send 1
    all ← ⎕ std.task.All [(q Send 0) ⋄ (q Stop 0) ⋄ (q Send 0)]
    old ← ⎕ q std.task.channel.Receive ⟨⟩
    (∧/ all) ∧ old ≡ ⟨item: 1⟩
⎕ Consumers q ←
    all ← ⎕ std.task.All [(q Read 0) ⋄ (q Stop 0) ⋄ (q Read 0)]
    ∧/ all
a ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: One⟩
b ← ⎕ std.task.channel.WithChannel ⟨capacity: 17, run: Many⟩
c ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Producers⟩
d ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Consumers⟩
⎕ std.io.console.Print a ∧ b ∧ c ∧ d
`, []string{"true"})
}

func testChannelMessages(t *testing.T) {
	verifyChannel(t, `⎕ Echo x ← x
⎕ Records q ←
    first ← ⟨name: "north", data: b"01234"⟩
    sent ← ⎕ q std.task.channel.Send first
    changed ← {255u8}⌾_.data[2] first
    sentAgain ← ⎕ q std.task.channel.Send changed
    a ← ⎕ q std.task.channel.Receive ⟨⟩
    b ← ⎕ q std.task.channel.Receive ⟨⟩
    (a.item ≡ first) ∧ (b.item ≡ changed) ∧ a.item ≢ b.item
⎕ Requests q ←
    sent ← ⎕ q std.task.channel.Send Echo 45
    received ← ⎕ q std.task.channel.Receive ⟨⟩
    value ← ⎕ received.item
    value = 45
⎕ Arrays q ←
    m ← (2‿3 ⍴ ⍳ 6)@[row,col]
    sent ← ⎕ q std.task.channel.Send m
    received ← ⎕ q std.task.channel.Receive ⟨⟩
    m ≡ received.item
⎕ Units q ←
    sent ← ⎕ q std.task.channel.Send ⟨⟩
    received ← ⎕ q std.task.channel.Receive ⟨⟩
    ⟨item: ⟨⟩⟩ ≡ received
a ← ⎕ std.task.channel.WithChannel ⟨capacity: 2, run: Records⟩
b ← ⎕ std.task.channel.WithChannel ⟨capacity: 2, run: Requests⟩
c ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Arrays⟩
d ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Units⟩
⎕ std.io.console.Print a ∧ b ∧ c ∧ d
`, []string{"true"})
}

func testChannelLimits(t *testing.T) {
	i := installed(t)
	app := i.write(t, `⎕ Save q ←
    insert ← q std.task.channel.Send 1
    remove ← q std.task.channel.Receive ⟨⟩
    ⟨queue: q, insert: insert, remove: remove⟩
⎕ Wrong q ←
    first ← ⎕ q std.task.channel.Send 0
    before ← ⎕ q std.task.channel.Receive ⟨⟩
    ⎕ q std.task.channel.Send "another form"
⎕ WrongShape q ←
    first ← ⎕ q std.task.channel.Send b"abc"
    ⎕ q std.task.channel.Send b"ab"
⎕ Abort n ← ↯ "producer failed"
⎕ Cancel q ← ⎕ std.task.All [(q std.task.channel.Receive ⟨⟩) ⋄ (Abort 0)]
⎕ timer Exercise q ←
    receive ← q std.task.channel.Receive ⟨⟩
    empty ← ⎕ timer std.task.Within ⟨duration: ⟨nanoseconds: 6000000⟩, work: receive⟩
    first ← ⎕ q std.task.channel.Send 77
    send ← q std.task.channel.Send 88
    full ← ⎕ timer std.task.Within ⟨duration: ⟨nanoseconds: 6000000⟩, work: send⟩
    earlier ← ⎕ receive
    now ← ⎕ send
    later ← ⎕ receive
    valid ← (empty ≡ ⟨expired: ⟨⟩⟩) ∧ (full ≡ empty) ∧ (earlier.item = 77) ∧ later.item = 88
    ⎕ std.io.console.Print valid
⎕ Run env ←
    code ← env.argv[0]
    code ≡ "zero" : ⎕ std.task.channel.WithChannel ⟨capacity: 0, run: Save⟩
    code ≡ "size" : ⎕ std.task.channel.WithChannel ⟨capacity: 9223372036854775808, run: Save⟩
    code ≡ "type" : ⎕ std.task.channel.WithChannel ⟨capacity: 2, run: Wrong⟩
    code ≡ "shape" : ⎕ std.task.channel.WithChannel ⟨capacity: 2, run: WrongShape⟩
    code ≡ "cancel" : ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Cancel⟩
    code ≡ "timer" : ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: {env.timer Exercise ⍵}⟩
    saved ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Save⟩
    code ≡ "send" : ⎕ saved.insert
    code ≡ "receive" : ⎕ saved.remove
    ⎕ saved.queue std.task.channel.Close ⟨⟩
⎕ Main env ⇐
    reply ← ⎕ Run env
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("channel%d", k), append([]string{"--grant", "argv", "--grant", "timer"}, mode...)...)
		out, msg := i.invoke(t, exe, "", 0, "timer")
		if out != "true\n" || msg != "" {
			t.Fatalf("after deadline, got %q %q", out, msg)
		}
		for id, fragment := range map[string]string{
			"zero": "positive capacity", "size": "capacity is too large", "type": "channel message form changed",
			"shape": "channel message form changed", "cancel": "producer failed",
			"send": "outside its scope", "receive": "outside its scope", "close": "outside its scope",
		} {
			out, msg := i.invoke(t, exe, "", 1, id)
			if out != "" {
				t.Fatalf("unexpected effects in %s: %q", id, out)
			}
			requireText(t, msg, fragment)
		}
	}
}
