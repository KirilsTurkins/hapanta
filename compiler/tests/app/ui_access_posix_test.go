//go:build linux || darwin

package app

import (
	"bufio"
	"bytes"
	"context"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strings"
	"testing"
	"time"
)

// Run the platform registry and a visible app on a private display and
// private session bus. No query or key ever goes to a user's desktop.
func linuxReader(t *testing.T, screen, driver, title, sample, want string, build func() string) {
	t.Helper()
	const daemon = "/usr/bin/dbus-daemon"
	const client = "/usr/bin/dbus-send"
	const registry = "/usr/libexec/at-spi2-registryd"
	for _, path := range []string{daemon, client, registry} {
		if _, err := os.Stat(path); os.IsNotExist(err) {
			t.Skipf("AT-SPI test needs %s", path)
		}
	}
	binary := build()
	ctx, cancel := context.WithTimeout(context.Background(), 25*time.Second)
	defer cancel()
	start := func(cmd *exec.Cmd) {
		if err := cmd.Start(); err != nil {
			t.Fatal(err)
		}
		t.Cleanup(func() { _ = cmd.Process.Kill(); _ = cmd.Wait() })
	}
	config := filepath.Join(t.TempDir(), "session.conf")
	const local = `<busconfig>
 <type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth>
 <policy context="default"><allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/></policy>
 </busconfig>`
	if err := os.WriteFile(config, []byte(local), 0600); err != nil {
		t.Fatal(err)
	}
	bus := exec.CommandContext(ctx, daemon, "--nofork", "--config-file="+config, "--print-address=1")
	pipe, err := bus.StdoutPipe()
	if err != nil {
		t.Fatal(err)
	}
	bus.Stderr = os.Stderr
	start(bus)
	addressLine, err := bufio.NewReader(pipe).ReadString('\n')
	address := strings.TrimSpace(addressLine)
	if err != nil || !strings.HasPrefix(address, "unix:") {
		t.Fatalf("private session %q, %v", addressLine, err)
	}
	env := append(os.Environ(), "DISPLAY="+screen, "HAPANTA_TEST_PRIVATE_DISPLAY="+screen,
		"DBUS_SESSION_BUS_ADDRESS="+address, "AT_SPI_BUS_ADDRESS="+address)
	command := func(path string, args ...string) *exec.Cmd {
		cmd := exec.CommandContext(ctx, path, args...)
		cmd.Env = env
		return cmd
	}
	service := command(registry)
	service.Stderr = os.Stderr
	start(service)
	const root = "/org/a11y/atspi/accessible/root"
	owner := "org.a11y.atspi.Registry"
	call := func(path, method string, args ...string) string {
		flags := []string{"--session", "--print-reply=literal", "--reply-timeout=1500", "--dest=" + owner, path, method}
		out, err := command(client, append(flags, args...)...).CombinedOutput()
		if err != nil || bytes.Contains(out, []byte("private-draft")) {
			t.Fatalf("reader %s on %s: %v\n%s", method, path, err, out)
		}
		return strings.Join(strings.Fields(string(out)), " ")
	}
	wait := func(read func() string, needle string) string {
		t.Helper()
		var got string
		until := time.Now().Add(5 * time.Second)
		for time.Now().Before(until) {
			got = read()
			if strings.Contains(got, needle) {
				return got
			}
			time.Sleep(40 * time.Millisecond)
		}
		t.Fatalf("AT-SPI waiting for %q, got %q", needle, got)
		return ""
	}
	owner = "org.freedesktop.DBus"
	wait(func() string { return call("/org/freedesktop/DBus", "org.freedesktop.DBus.ListNames") }, "org.a11y.atspi.Registry")
	owner = "org.a11y.atspi.Registry"
	title += " " + sample
	app := command(binary, title, sample)
	var out, diagnostics bytes.Buffer
	app.Stdout = &out
	app.Stderr = &diagnostics
	if err := app.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if app.ProcessState == nil {
			_ = app.Process.Kill()
			_ = app.Wait()
		}
	}()
	children := func(path string) string { return call(path, "org.a11y.atspi.Accessible.GetChildren") }
	find := regexp.MustCompile(`(:[0-9]+\.[0-9]+) (/org/a11y/atspi/accessible/[[:alnum:]]+)`)
	child := func(path string, n int) [][]string {
		t.Helper()
		result := find.FindAllStringSubmatch(children(path), -1)
		if len(result) != n {
			t.Fatalf("reader children of %s: %v, want %d", path, result, n)
		}
		return result
	}
	wait(func() string { return children(root) }, root)
	owner = child(root, 1)[0][1]
	frame := child(root, 1)[0][2]
	finish := func() {
		t.Helper()
		if log, err := command(driver, title).CombinedOutput(); err != nil {
			t.Fatalf("reader input %v\n%s", err, log)
		}
		if err := app.Wait(); err != nil || strings.TrimSpace(out.String()) != want || diagnostics.Len() != 0 {
			t.Fatalf("reader input %v, got %q, stderr %q", err, out.String(), diagnostics.String())
		}
	}
	if sample == "rows" {
		table := child(frame, 2)[1][2]
		const get = "org.freedesktop.DBus.Properties.Get"
		const target = "string:org.a11y.atspi.Accessible"
		requireText(t, call(table, get, target, "string:Name"), "Orders")
		requireText(t, call(table, get, target, "string:Description"), "13 / 16 · Order 113")
		finish()
		return
	}
	fields := child(frame, 5)
	draft, hidden, locked := fields[0][2], fields[1][2], fields[2][2]
	const text = "org.a11y.atspi.Text"
	const props = "org.freedesktop.DBus.Properties.Get"
	const interfaces = "org.a11y.atspi.Accessible.GetInterfaces"
	if strings.Contains(call(hidden, interfaces), text) {
		t.Fatal("password advertised text access")
	}
	requireText(t, call(hidden, "org.a11y.atspi.Accessible.GetRoleName"), "password text")
	requireText(t, call(locked, text+".GetText", "int32:0", "int32:-1"), "Probe")
	expect := func(want, method string, args ...string) {
		t.Helper()
		if got := call(draft, text+"."+method, args...); got != want {
			t.Fatalf("%s gave %q, want %q", method, got, want)
		}
	}
	// Check before adjusting the slider, which can scroll the draft out
	// of a high-DPI window. The accent and base share one painted cluster.
	for _, coords := range []string{"uint32:0", "uint32:1", "uint32:2"} {
		bounds := func(offset string) string {
			return call(draft, text+".GetCharacterExtents", "int32:"+offset, coords)
		}
		expect(bounds("0"), "GetCharacterExtents", "int32:1", coords)
		expect(bounds("2"), "GetRangeExtents", "int32:2", "int32:3", coords)
		expect("int32 0 int32 0 int32 0 int32 0", "GetCharacterExtents", "int32:14", coords)
		var x, y, w, h int
		hand := bounds("2")
		if _, err := fmt.Sscanf(hand, "int32 %d int32 %d int32 %d int32 %d", &x, &y, &w, &h); err != nil || w <= 0 || h <= 0 {
			t.Fatalf("invalid bounds for emoji in %s coordinates: %q", coords, hand)
		}
		expect("int32 2", "GetOffsetAtPoint", fmt.Sprintf("int32:%d", x+w/2), fmt.Sprintf("int32:%d", y+h/2), coords)
		expect("int32 -1", "GetOffsetAtPoint", "int32:-2147483648", "int32:-2147483648", coords)
	}
	slider, progress := fields[3][2], fields[4][2]
	const value = "org.a11y.atspi.Value"
	const set = "org.freedesktop.DBus.Properties.Set"
	number := func(path, key string) string {
		return call(path, props, "string:"+value, "string:"+key)
	}
	requireText(t, call(slider, interfaces), value)
	requireText(t, number(slider, "MinimumValue"), "double 0")
	requireText(t, number(slider, "MaximumValue"), "double 10")
	requireText(t, number(slider, "MinimumIncrement"), "double 2")
	requireText(t, number(slider, "CurrentValue"), "double 2")
	requireText(t, number(progress, "CurrentValue"), "double 30")
	requireText(t, number(progress, "MaximumValue"), "double 100")
	for _, bad := range []struct{ path, input string }{{slider, "11"}, {slider, "4.5"}, {progress, "60"}} {
		out, err := command(client, "--session", "--print-reply=literal", "--reply-timeout=1500", "--dest="+owner, bad.path, set,
			"string:"+value, "string:CurrentValue", "variant:double:"+bad.input).CombinedOutput()
		if err == nil || !bytes.Contains(out, []byte("Error org.freedesktop.DBus.Error.")) {
			t.Fatalf("invalid value %s returned %v %q", bad.input, err, out)
		}
	}
	call(slider, set, "string:"+value, "string:CurrentValue", "variant:double:5")
	wait(func() string { return number(slider, "CurrentValue") }, "double 6")
	for _, key := range []string{"CharacterCount", "CaretOffset"} {
		requireText(t, call(draft, props, "string:"+text, "string:"+key), "int32 14")
	}
	expect("👋", "GetText", "int32:2", "int32:3")
	expect("Á int32 0 int32 2", "GetStringAtOffset", "int32:1", "uint32:0")
	expect("Rīga int32 4 int32 8", "GetStringAtOffset", "int32:6", "uint32:1")
	expect("Two. int32 10 int32 14", "GetStringAtOffset", "int32:11", "uint32:2")
	for _, level := range []string{"uint32:3", "uint32:4"} {
		expect("Á👋 Rīga. int32 0 int32 10", "GetStringAtOffset", "int32:4", level)
	}
	expect("boolean false", "SetCaretOffset", "int32:1")
	expect("boolean false", "SetCaretOffset", "int32:15")
	expect("boolean true", "AddSelection", "int32:0", "int32:3")
	wait(func() string { return call(draft, text+".GetSelection", "int32:0") }, "int32 0 int32 3")
	expect("boolean false", "SetSelection", "int32:1", "int32:4", "int32:8")
	expect("boolean true", "SetSelection", "int32:0", "int32:4", "int32:8")
	wait(func() string { return call(draft, text+".GetSelection", "int32:0") }, "int32 4 int32 8")
	finish()
}
