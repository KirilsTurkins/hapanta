package app

import "testing"

func testValueSearchOffsets(t *testing.T) {
	plan := verifyCells(t, `First data ←
    hit ← data ⍳ 58u8
    hit ≡ ⟨absent: ⟨⟩⟩ : ¯1
    hit.found
Last data ←
    hit ← (⌽ data) ⍳ 58u8
    ⟨absent: ⟨⟩⟩ ≢ hit : hit.found
    ¯1
Edges data ←
    marks ← data ≤ 32u8
    before ← marks ⍳ false
    before ≡ ⟨absent: ⟨⟩⟩ : b""
    after ← (⌽ marks) ⍳ false
    ¬ ("found" ⍙ after).exists : b""
    data[before.found…((≢ data) - after.found)]
Location bytes ←
    hit ← (b"aba" ⍷ bytes) ⍳ true
    ¬ ("found" ⍙ hit).exists : ¯1
    hit.found
Optional bytes ←
    hit ← bytes ⍳ 58u8
    ("found" ⍙ hit).value
Pair bytes ←
    a ← bytes ⍳ 58u8
    b ← bytes ⍳ 59u8
    ("absent" ⍙ a).exists : ¯1
    ("absent" ⍙ b).exists : ¯2
    b.found - a.found
Retain bytes ←
    hit ← bytes ⍳ 58u8
    ⟨hit: hit, ok: ("found" ⍙ hit).exists⟩
Other bytes ←
    hit ← bytes ⍳ 58u8
    hit ≡ ⟨absent: 0⟩
⎕ After item ←
    hit ← item.data ⍳ 58u8
    _ ← ⎕ std.io.console.Print item.base > 0
    next ← item.base + 1
    ("found" ⍙ hit).exists : ⟨position: hit.found, next: next⟩
    ⟨position: ¯1, next: next⟩
⎕ Resume data ←
    value ← ⎕ After ⟨data: data.bytes, base: 1152921504606846975⟩
    ⎕ std.io.console.Print value ≡ ⟨position: data.expected, next: 1152921504606846976⟩
⎕ Save data ←
    hit ← data ⍳ 58u8
    _ ← ⎕ std.io.console.Print ("found" ⍙ hit).exists
    hit
⎕ Check data ←
    answer ← ⎕ Save data
    ⎕ std.io.console.Print answer ≡ ⟨found: 3⟩
⎕ std.io.console.Print (First b":") ≡ 0
⎕ std.io.console.Print (First b"") ≡ ¯1
⎕ std.io.console.Print (First b"ab:cd:e") ≡ 2
⎕ std.io.console.Print (Last b"ab:cd:e") ≡ 1
⎕ std.io.console.Print (Last b"abcdef") ≡ ¯1
⎕ std.io.console.Print (Edges b"") ≡ b""
⎕ std.io.console.Print (Edges b"  ") ≡ b""
⎕ std.io.console.Print (Edges b" \tx z  ") ≡ b"x z"
⎕ std.io.console.Print (Location b"abab") ≡ 0
⎕ std.io.console.Print (Location b"aaababa") ≡ 2
⎕ std.io.console.Print (Location b"aa") ≡ ¯1
⎕ std.io.console.Print (Optional b"") ≡ ⟨⟩
⎕ std.io.console.Print (Optional b"a:") ≡ 1
⎕ std.io.console.Print (Pair b"abc:123;") ≡ 4
⎕ std.io.console.Print (Pair b";:") ≡ ¯1
⎕ std.io.console.Print (Pair b"abc") ≡ ¯1
⎕ std.io.console.Print (Pair b":") ≡ ¯2
⎕ std.io.console.Print (Retain b"") ≡ ⟨hit: ⟨absent: ⟨⟩⟩, ok: false⟩
⎕ std.io.console.Print (Retain b"ab:") ≡ ⟨hit: ⟨found: 2⟩, ok: true⟩
⎕ std.io.console.Print ¬ Other b""
⎕ Check b"abc:"
⎕ Resume ⟨bytes: b"ab:", expected: 2⟩
⎕ Resume ⟨bytes: b"x", expected: ¯1⟩
`, 26)
	requireText(t, plan, "First  unboxed searches=1", "Last  unboxed searches=1", "Edges  unboxed searches=2",
		"Location  unboxed searches=1", "Optional  unboxed searches=1", "Pair  unboxed searches=2")
	excludeText(t, plan, "Retain  unboxed searches=", "Other  unboxed searches=", "Save  unboxed searches=", "After  unboxed searches=")
	requireText(t, plan, "After  request continuations=1")
	compareFaults(t, `Read data ←
    hit ← data ⍳ 58u8
    ("found" ⍙ hit).exists : hit.found
    hit.found + 1
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Read ⊤ env.argv[0]
`, 2, "program.hap")
}
