package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Bind heterogeneous tables and compare the plan using a migration grant
// pointing at a nonexistent database. Inspection must leave it nonexistent.
func TestSchemaBindings(t *testing.T) {
	i := installed(t)
	path := filepath.Join(i.work, "unused.hapdb")
	code := i.write(t, `region ← std.storage.db.Table ⟨name: "region", key: _.id, row: ⟨id: text⟩⟩
other ← std.storage.db.Table ⟨name: "region", key: _.id, row: ⟨id: i32⟩⟩
city ← std.storage.db.Table ⟨name: "city", key: _.id, row: ⟨id: i32, owner: ⟨code: text⟩, tags: text[·]⟩⟩
entry ← std.storage.db.Table ⟨name: "address", key: _.id, row: ⟨id: ℤ, city: i32⟩⟩
street ← std.storage.db.Relation ⟨from: ⟨table: entry, field: _.city⟩, to: ⟨table: city, field: _.id⟩, onDelete: "restrict"⟩
hereLink ← std.storage.db.Relation ⟨from: ⟨table: city, field: _.owner.code⟩, to: ⟨table: region, field: "id"⟩, onDelete: "cascade"⟩
index ← city std.storage.db.Index ⟨name: "byCode", fields: [_.owner.code], unique: 0⟩
normal ← ⟨version: 1, tables: city‿entry‿region, indexes: [index], relations: street‿hereLink⟩

Cycle _ ←
    A ← {std.storage.db.Table ⟨name: ⍵, key: _.id, row: ⟨id: ℤ, foreign: ℤ⟩⟩}
    x ← A "x"
    y ← A "y"
    a Link b ← std.storage.db.Relation ⟨from: ⟨table: a, field: _.foreign⟩, to: ⟨table: b, field: _.id⟩, onDelete: "restrict"⟩
    std.storage.db.Schema ⟨version: 1, tables: x‿y, indexes: [], relations: (x Link y)‿(y Link x)⟩

Build mode ←
    mode ≡ "cycle" : Cycle ⟨⟩
    self ← std.storage.db.Relation ⟨from: ⟨table: region, field: _.id⟩, to: ⟨table: region, field: _.id⟩, onDelete: "restrict"⟩
    mode ≡ "self" : std.storage.db.Schema ⟨version: 1, tables: [region], indexes: [], relations: [self]⟩
    mode ≡ "empty" : std.storage.db.Schema ⟨version: 1, tables: [], indexes: [], relations: []⟩
    mode ≡ "order" : std.storage.db.Schema {region‿entry‿city}⌾_.tables normal
    mode ≡ "version" : std.storage.db.Schema {0}⌾_.version normal
    mode ≡ "duplicate" : std.storage.db.Schema {region‿region}⌾_.tables normal
    mode ≡ "indexes" : std.storage.db.Schema {index‿index}⌾_.indexes normal
    mode ≡ "table" : std.storage.db.Schema {city‿entry‿other}⌾_.tables normal
    mode ≡ "missing" : std.storage.db.Schema {city‿entry}⌾_.tables normal
    mode ≡ "type" : std.storage.db.Schema {[std.storage.db.Relation ⟨from: ⟨table: city, field: _.id⟩, to: ⟨table: region, field: _.id⟩, onDelete: "restrict"⟩]}⌾_.relations normal
    mode ≡ "policy" : std.storage.db.Schema {[std.storage.db.Relation ⟨from: ⟨table: city, field: _.owner.code⟩, to: ⟨table: region, field: _.id⟩, onDelete: "erase"⟩]}⌾_.relations normal
    mode ≡ "column" : std.storage.db.Schema {[city std.storage.db.Index ⟨name: "bad", fields: [_.tags], unique: true⟩]}⌾_.indexes normal
    mode ≡ "key" : std.storage.db.Schema {[std.storage.db.Table ⟨name: "a", row: ⟨id: ℤ⟩, key: [_.id ⋄ _.id]⟩]}⌾_.tables normal
    mode ≡ "identity" : std.storage.db.Schema {[std.storage.db.Table ⟨name: "a b", row: ⟨id: ℤ⟩, key: _.id⟩]}⌾_.tables normal
    mode ≡ "forged" : normal
    std.storage.db.Schema normal

⎕ Main env ⇐
    result ← ⎕ env.migrate std.storage.db.Plan Build env.argv[0]
    result ≡ ⟨cyclicRelations: ⟨⟩⟩ : 0
    plan ← result.planned
    a ← ⎕ std.io.console.Print plan.identity
    b ← ⎕ std.io.console.Print plan.steps
    0
`)
	faults := []struct{ mode, reason string }{
		{"version", "invalid schema version"}, {"duplicate", "duplicate table"},
		{"indexes", "duplicate index"}, {"missing", "unbound table definition"},
		{"table", "unbound table definition"}, {"type", "incompatible foreign key"},
		{"policy", "invalid onDelete action"}, {"column", "orderable scalar key field"},
		{"key", "duplicate field in key"}, {"identity", "invalid storage name"},
		{"forged", "seal"},
	}
	var previous string
	for _, opt := range []string{"optimized", "reference"} {
		flags := []string{"--grant", "migrate=" + path, "--grant", "argv"}
		if opt == "reference" {
			flags = append(flags, "--no-opt")
		}
		exe := i.build(t, code, opt, flags...)
		plan := execute(t, false, exe, "normal")
		requireText(t, plan, "create system tables", "create index byCode", "record version 1")
		parent, child, leaf := strings.Index(plan, "create table region"), strings.Index(plan, "create table city"), strings.Index(plan, "create table address")
		if parent < 0 || child <= parent || leaf <= child {
			t.Fatalf("parent tables must be created first\n%s", plan)
		}
		if got := execute(t, false, exe, "order"); got != plan || previous != "" && previous != plan {
			t.Fatalf("inconsistent plans\n%s\n%s\n%s", got, plan, previous)
		}
		previous = plan
		requireText(t, execute(t, false, exe, "empty"), "create system tables", "record version 1")
		requireText(t, execute(t, false, exe, "self"), "create table region", "record version 1")
		if got := execute(t, false, exe, "cycle"); got != "" {
			t.Fatalf("expected a cycle before migration, got %q", got)
		}
		for _, tc := range faults {
			t.Run(opt+"/"+tc.mode, func(t *testing.T) {
				requireText(t, execute(t, true, exe, tc.mode), tc.reason)
			})
		}
		if _, err := os.Stat(path); !os.IsNotExist(err) {
			t.Fatalf("migration planning opened a database: %v", err)
		}
	}
}
