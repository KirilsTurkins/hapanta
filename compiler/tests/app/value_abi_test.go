package app

import (
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"testing"
)

// A helper that starts consulting a previously unused input must also
// ask the code generator to supply it. Check the first four Win64
// parameters, including the arithmetic helpers emitted by VALUE_OP.
// New helpers outside the table get all four registers by default.
func testValueABI(t *testing.T) {
	root := filepath.Join("..", "..", "..")
	read := func(path string) string {
		t.Helper()
		data, err := os.ReadFile(path)
		if err != nil {
			t.Fatal(err)
		}
		return string(data)
	}
	signatures := map[string][]string{}
	declaration := regexp.MustCompile(`\bHAP_ENTRY\s+Word\s+hp_local_(\w+|##name)\s*\(([^)]*)\)\s*\{`)
	generated := regexp.MustCompile(`(?m)^VALUE_OP\((\w+)\)`)
	files, err := filepath.Glob(filepath.Join(root, "runtime", "values", "*.cpp"))
	if err != nil {
		t.Fatal(err)
	}
	for _, file := range files {
		code := read(file)
		for _, fields := range declaration.FindAllStringSubmatch(code, -1) {
			args := strings.Split(fields[2], ",")
			if len(args) < 4 {
				t.Fatalf("invalid signature for %s", fields[1])
			}
			if fields[1] == "##name" {
				for _, op := range generated.FindAllStringSubmatch(code, -1) {
					signatures[op[1]] = args
				}
			} else {
				signatures[fields[1]] = args
			}
		}
	}

	table := read(filepath.Join(root, "compiler", "x64", "value_calls.cpp"))
	entry := regexp.MustCompile(`\{\s*"(\w+)"\s*,\s*\{\s*([ABCS|\s]+),\s*Tag::`)
	rows := entry.FindAllStringSubmatch(table, -1)
	if len(rows) == 0 || len(rows) != strings.Count(table, "Tag::") {
		t.Fatal("could not read all primitive calling conventions")
	}
	for _, row := range rows {
		name, inputs := row[1], row[2]
		args, ok := signatures[name]
		if !ok {
			t.Errorf("missing definition for hp_local_%s", name)
			continue
		}
		for i, reg := range "ABCS" {
			if strings.ContainsRune(inputs, reg) {
				continue
			}
			arg := strings.Join(strings.Fields(args[i]), "")
			if arg != "Word" && arg != "Space*" {
				t.Errorf("hp_local_%s needs register %c for %s", name, reg, strings.TrimSpace(args[i]))
			}
		}
	}
	t.Logf("verified register inputs of %d helpers", len(rows))
}
