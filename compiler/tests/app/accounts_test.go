package app

import (
	"bytes"
	"encoding/json"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
)

// The file command uses an installed Hapanta program. All calls refer to a
// temporary JSON document. Never enroll an identity in a project or log it.
func TestAccountCommand(t *testing.T) {
	env := installed(t)
	file := filepath.Join(env.work, "team λ.json")
	const limit = 1 << 20
	type profile struct {
		Accounts []struct{ SID, Tenant, Subject string }
		Rights   []struct{ SID, Right string }
	}
	list := func() profile {
		t.Helper()
		before := read(t, file)
		output := env.compiler(t, "account", "list", file)
		var rows, stored profile
		if err := json.Unmarshal([]byte(output), &rows); err != nil {
			t.Fatal("account list returned invalid JSON")
		}
		if !bytes.Equal(before, read(t, file)) {
			t.Fatal("account list modified the profile")
		}
		if json.Unmarshal(before, &stored) != nil || !reflect.DeepEqual(stored, rows) {
			t.Fatal("list disagrees with saved profile")
		}
		return rows
	}
	unchanged := func(args ...string) string {
		t.Helper()
		before := read(t, file)
		msg := reject(t, append([]string{"account"}, args...)...)
		if !bytes.Equal(before, read(t, file)) {
			t.Fatal("rejected operation modified a profile")
		}
		if _, err := os.Stat(file + ".lock"); !os.IsNotExist(err) {
			t.Fatal("rejected operation left the lock behind")
		}
		return msg
	}

	requireText(t, reject(t, "account", "list", file), "missing account profile")
	add := []string{"add", file, "@current", "north", "Λογαριασμός", "view", "edit", "view"}
	env.compiler(t, append([]string{"account"}, add...)...)
	rows := list()
	if len(rows.Accounts) != 1 || len(rows.Rights) != 2 {
		t.Fatal("expected one account and two distinct rights")
	}
	user := rows.Accounts[0]
	if user.SID == "" || user.Tenant != "north" || user.Subject != "Λογαριασμός" ||
		rows.Rights[0].SID != user.SID || rows.Rights[1].SID != user.SID ||
		rows.Rights[0].Right != "view" || rows.Rights[1].Right != "edit" {
		t.Fatal("round trip changed the account or rights")
	}
	requireText(t, unchanged(add...), "Account already registered")
	env.compiler(t, "account", "remove", file, "@current")
	rows = list()
	if rows.Accounts == nil || rows.Rights == nil || len(rows.Accounts)+len(rows.Rights) != 0 {
		t.Fatal("removal must remove the account and its rights")
	}

	save(t, file, "{")
	unchanged(add...)
	save(t, file, strings.Repeat(" ", limit+1))
	requireText(t, unchanged("list", file), "invalid account profile")

	// Exercise both sides of the limit. The current file fits exactly,
	// but appending another record must fail before publication.
	const start = `{"accounts":[{"sid":"demo","tenant":"local","subject":"`
	const end = `"}],"rights":[]}`
	save(t, file, start+strings.Repeat("x", limit-len(start)-len(end))+end)
	if len(list().Accounts) != 1 {
		t.Fatal("could not read a profile at the exact limit")
	}
	requireText(t, unchanged(add...), "Account profile would exceed 1 MiB")
}

// Grant loading precedes Main. Exercise the bootstrap boundary using only
// synthetic identifiers and a temporary file. No credential lookup occurs.
func testIdentityGrant(t *testing.T) {
	env := installed(t)
	path := filepath.Join(env.work, "fixture λ.json")
	const good = `{"rights":[{"right":"draft.read","sid":"A"}],"accounts":[{"s\u0069d":"A","subject":"\ud83e\udd89","tenant":"a∕b"}]}`
	const empty = `{"accounts":[],"rights":[]}`
	const one = `{"sid":"A","subject":"B","tenant":"C"}`
	const grant = `{"right":"write","sid":"A"}`
	rows := func(users, rights string) string { return `{"accounts":[` + users + `],"rights":[` + rights + `]}` }
	invalid := []string{"", empty + "0", empty + strings.Repeat(" ", (1<<20)-len(empty)+1),
		`{"accounts":[],"accounts":[]}`, `{"accounts":[],"rights":[],"other":true}`, `{"accounts":null,"rights":[]}`,
		rows(one+","+one, ""), rows(one+`,{"sid":"Z","subject":"B","tenant":"C"}`, ""),
		rows("", grant), rows(one, grant+","+grant), rows(one+",", grant),
		rows(`{"sid":"A","subject":"B","tenant":"C","s\u0069d":"D"}`, ""),
		rows(`{"sid":"A","subject":"B","tenant":""}`, ""),
		rows(`{"sid":"A","subject":4,"tenant":"C"}`, ""),
		rows(`{"sid":"A","subject":"B"}`, ""),
		rows(`{"sid":"A","subject":"\udc00","tenant":"C"}`, ""),
		rows(`{"sid":"A","subject":"\ud800\u0000","tenant":"C"}`, ""),
		rows(one, `{"sid":"A","right":""}`), strings.Replace(good, "draft.read", string([]byte{0xc0, 0x80}), 1)}
	src := env.write(t, `⎕ Main env ⇐
    attempt ← ⎕ env.identity std.auth.SignIn ⟨⟩
    attempt ≢ ⟨refused: ⟨⟩⟩ : 2
    0
`)
	for k, mode := range bothModes {
		save(t, path, empty)
		exe := env.build(t, src, []string{"account", "account-reference"}[k], append([]string{"--grant", "identity=" + path}, mode...)...)
		for _, raw := range []string{empty, good, rows(one, grant), empty + strings.Repeat(" ", (1<<20)-len(empty))} {
			save(t, path, raw)
			env.success(t, exe, "", "")
		}
		for i, raw := range invalid {
			save(t, path, raw)
			reply := command{isolated: true, dir: env.root, failure: true}.execute(t, exe)
			if len(reply.stdout) > 0 || len(reply.stderr) == 0 {
				t.Fatalf("invalid profile %d did not fail before entry", i)
			}
		}
	}
}
