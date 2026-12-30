package app

import (
	"path/filepath"
	"testing"
)

func TestVisitors(t *testing.T) {
	t.Run("grants", testVisitorGrants)
	t.Run("transport", testVisitorTransport)
	t.Run("isolation", testVisitorIsolation)
}

func testVisitorGrants(t *testing.T) {
	plan := verifyCells(t, `right ← ⟨right: "write", id: 12⟩
rights ← std.http.TestUser [right]
empty ← std.http.TestUser []
letters ← std.http.TestUser "one"‿"two"
numbers ← std.http.TestUser 1i32‿2i32
boxed ← std.http.TestUser [⊂ "read"]
many ← std.http.TestUser ⍳ 2000
⎕ std.io.console.Print rights std.http.Can right
⎕ std.io.console.Print ¬ rights std.http.Can ⟨id: 14, right: "write"⟩
⎕ std.io.console.Print ¬ empty std.http.Can ⟨⟩
⎕ std.io.console.Print letters std.http.Can "two"
⎕ std.io.console.Print ¬ letters std.http.Can ["two"]
⎕ std.io.console.Print numbers std.http.Can 2i32
⎕ std.io.console.Print ¬ numbers std.http.Can 2
⎕ std.io.console.Print boxed std.http.Can ⊂ "read"
⎕ std.io.console.Print ¬ boxed std.http.Can "read"
⎕ std.io.console.Print many std.http.Can 1999
⎕ std.io.console.Print ¬ many std.http.Can 2000
`, 11)
	excludeText(t, plan, "hp_test_user", "hp_can(")
}

func testVisitorTransport(t *testing.T) {
	verifyCells(t, `⎕ Access request ←
    user ← request.user
    one ← user std.http.Can "read"
    two ← user std.http.Can ⊂ "write"
    three ← user std.http.Can ⟨code: 7⟩
    four ← ¬ user std.http.Can "write"
    (one ∧ two ∧ three ∧ four) : 200 std.http.Json true
    403 std.http.Json false

route ← "/private" std.http.Get {Access ⍵}
⎕ Check client ←
    ⟨received: response⟩ ↞ ⎕ client std.http.Send ⟨method: "GET", path: "/private", body: b""⟩
    response.status
⎕ Main env ⇐
    grants ← (⊂ "read")‿(⊂ ⊂ "write")‿(⊂ ⟨code: 7⟩)
    ⟨observed: first⟩ ↞ ⎕ std.dev.test.WithServer ⟨routes: [route], grants: grants, run: Check⟩
    ⟨observed: second⟩ ↞ ⎕ std.dev.test.WithServer ⟨routes: [route], grants: [], run: Check⟩
    ⟨invalidRoutes: issue⟩ ↞ ⎕ std.dev.test.WithServer ⟨routes: route‿route⟩
    a ← ⎕ std.io.console.Print first.reply ≡ 200
    b ← ⎕ std.io.console.Print second.reply ≡ 403
    c ← ⎕ std.io.console.Print issue.position ≡ 1
    0
`, 3)
}

func testVisitorIsolation(t *testing.T) {
	for _, body := range []string{
		"user ← false shared.visitors.Register []",
		"user ← std.visitors.Register []",
		"user ← native.http.TestUser []",
	} {
		reject(t, "check", source(t, body+"\n⎕ std.io.console.Print user\n"))
	}
	for _, body := range []string{"7", "text[2]", "2‿2 ⍴ ⍳ 4"} {
		requireText(t, reject(t, "run", source(t, "user ← std.http.TestUser "+body+"\n⎕ std.io.console.Print (⍰ user).kind\n")), "expected a permissions vector")
	}
	src := source(t, `other ← ⍠ ⟨grants: ·, openBoxes: flag⟩
user ← other ⊂ ⟨grants: ⊂ ["read"], openBoxes: false⟩
⎕ std.io.console.Print user std.http.Can "read"
`)
	requireText(t, reject(t, "run", src), "seal")
	// A package sees the same standard library as a standalone source.
	root := t.TempDir()
	save(t, filepath.Join(root, "package.hap"), `⟨name: "test/visitors", needs: ⟨⟩, exposes: ["main"]⟩`)
	main := save(t, filepath.Join(root, "main.hap"), `⎕ std.io.console.Print (std.http.TestUser ["x"]) std.http.Can "x"
`)
	checkLines(t, run(t, "run", main), []string{"true"})
}
