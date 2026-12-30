package main

import (
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"

	"hapanta.local/checks/tools/launcher/internal/compiler"
)

func TestLauncherArguments(t *testing.T) {
	if _, err := parse([]string{"--hapanta", "prepare", "--grant", "files=private-config", "--quiet"}); err == nil ||
		!strings.Contains(err.Error(), "--policy") || strings.Contains(err.Error(), "private-config") {
		t.Fatal("configured grant must direct the operator to a policy without repeating its value")
	}
	for _, args := range [][]string{
		{"--unknown"}, {"--root="}, {"--policy="},
		{"--root", "first", "--root", "other"},
		{"--policy", "a", "--policy", "b"},
		{"--grant", "argv", "--grant", "argv"},
		{"--grant", "files=secret"}, {"--grant", "stdout\x00"},
		{"--uninstall", "--inspect"}, {"--inspect", "--grant", "argv"},
		{"--rollback", "--repair"}, {"--repair", "--repair"},
	} {
		o, err := parse(append([]string{"--hapanta", "prepare"}, append(args, "--quiet")...))
		if err == nil || !o.quiet {
			t.Errorf("%q must fail without a dialog", args)
		}
	}
}

func TestTerminalApproval(t *testing.T) {
	m := compiler.Manifest{Required: []string{"terminal"}}
	quiet, err := parse([]string{"--hapanta", "prepare", "--quiet"})
	if err != nil {
		t.Fatal(err)
	}
	if _, err := quiet.permissions(m); err == nil {
		t.Fatal("quiet preparation needs an explicit terminal grant")
	}
	interactive, err := parse(nil)
	if err != nil {
		t.Fatal(err)
	}
	roles, err := interactive.permissions(m)
	if err != nil || !reflect.DeepEqual(roles, []string{"terminal"}) {
		t.Fatalf("interactive approval should include the requested terminal role, got %q, %v", roles, err)
	}
}

func TestExplicitApprovals(t *testing.T) {
	m := compiler.Manifest{Required: []string{"argv", "network"}, Optional: []string{"timer"}}
	path := filepath.Join(t.TempDir(), "policy.json")
	for _, raw := range []string{
		`{"network":"","network":""}`, `{"network":null}`, `{"network":"\u0000"}`,
		`{"argv":""}`, `{"timer":[""]}`, `{} {}`, `{"files":`, `[]`, "\xff",
	} {
		put(t, path, []byte(raw))
		if _, err := parse([]string{"--hapanta", "prepare", "--quiet", "--grant", "argv", "--policy", path}); err == nil {
			t.Error("accepted a malformed or duplicate approval")
		}
	}
	put(t, path, []byte(`{"network":"listen:127.0.0.1:0"}`))
	for _, quiet := range []bool{false, true} {
		o, err := parse(nil)
		if err != nil {
			t.Fatal(err)
		}
		o.quiet = quiet
		if _, err := o.permissions(m); err == nil {
			t.Fatal("no approval given for network access")
		}
	}
	o, err := parse([]string{"--hapanta", "prepare", "--quiet", "--grant", "argv", "--policy", path})
	if err != nil {
		t.Fatal(err)
	}
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
	roles, err := o.permissions(m)
	if err != nil || !reflect.DeepEqual(roles, []string{"argv", "network"}) || o.grants["network"] != "listen:127.0.0.1:0" {
		t.Fatalf("unexpected approval %v %v", roles, err)
	}
}
