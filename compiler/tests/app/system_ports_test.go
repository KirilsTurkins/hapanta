package app

import (
	"archive/zip"
	"bytes"
	"encoding/hex"
	"io"
	"net"
	"os"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"testing"
	"time"
)

func openSystemQueue(name string) (io.WriteCloser, error) {
	if runtime.GOOS == "windows" {
		return os.OpenFile(`\\.\mailslot\`+name, os.O_WRONLY, 0)
	}
	path := filepath.Join("/tmp", "hapanta-ipc-"+strconv.Itoa(os.Geteuid()), "queue-"+name)
	return net.Dial("unixgram", path)
}

func TestSystemPorts(t *testing.T) {
	for _, mode := range bothModes {
		flags := append([]string(nil), mode...)
		label := "optimized"
		if len(flags) != 0 {
			label = "reference"
		}
		t.Run(label, func(t *testing.T) {
			env := installed(t)
			root := t.TempDir()
			run := func(t *testing.T, name string, grants ...string) {
				t.Helper()
				options := append([]string{"--grant", "stdout", "--force"}, flags...)
				for _, grant := range grants {
					options = append(options, "--grant", grant)
				}
				exe := env.build(t, "library/tests/fixtures/system/"+name+".hap", name, options...)
				env.success(t, exe, "", "done")
			}
			t.Run("volumes", func(t *testing.T) {
				dir := t.TempDir()
				run(t, "volumes", "files=manage:"+dir)
				one, err := os.Stat(filepath.Join(dir, "Sample"))
				if err != nil {
					t.Fatal(err)
				}
				other := filepath.Join(dir, "other")
				two, err := os.Stat(other)
				if err != nil || !os.SameFile(one, two) || string(read(t, other)) != "a\x00c" {
					t.Fatal("expected a second link to the zeroed file", err)
				}
			})
			t.Run("symlink", func(t *testing.T) {
				dir := t.TempDir()
				save(t, filepath.Join(dir, "source"), "data")
				options := append([]string{"--grant", "stdout", "--grant", "files=manage:" + dir}, flags...)
				exe := env.build(t, "library/tests/fixtures/system/symlink.hap", "symlink", options...)
				out, stderr := env.invoke(t, exe, "", 0)
				name := filepath.Join(dir, "relative")
				if strings.TrimSpace(out) == "unavailable" && stderr == "" {
					if _, err := os.Lstat(name); !os.IsNotExist(err) {
						t.Fatal("failed symlink left an entry", err)
					}
					t.Skip("symlink creation unavailable on this host")
				}
				target, err := os.Readlink(name)
				if err != nil || target != "source" || strings.TrimSpace(out) != "linked" || stderr != "" {
					t.Fatal(out, stderr, target, err)
				}
			})
			t.Run("observations", func(t *testing.T) {
				run(t, "observations", "user", "system", "lifecycle")
			})
			t.Run("controllers", func(t *testing.T) { run(t, "controllers") })
			t.Run("external", func(t *testing.T) {
				name := "hapanta_external_" + strconv.Itoa(os.Getpid())
				options := append([]string{"--grant", "stdout", "--grant", "lifecycle", "--grant", "ipc=queue:" + name}, flags...)
				exe := env.build(t, "library/tests/fixtures/system/receiver.hap", "receiver", options...)
				// Independently open the native endpoint from this Go process.
				stop := make(chan struct{})
				done := make(chan struct{})
				go func() {
					defer close(done)
					retry := time.NewTicker(15 * time.Millisecond)
					defer retry.Stop()
					for {
						select {
						case <-stop:
							return
						case <-retry.C:
							out, err := openSystemQueue(name)
							if err != nil {
								continue
							}
							_, err = out.Write([]byte("external"))
							if closeErr := out.Close(); err != nil || closeErr != nil {
								t.Error(err, closeErr)
							}
							return
						}
					}
				}()
				defer func() { close(stop); <-done }()
				env.success(t, exe, "", "done")
			})
			t.Run("uart", func(t *testing.T) {
				grant := "serial=COM9999"
				if runtime.GOOS != "windows" {
					grant = "serial=/dev/ttyHapantaMissing"
				}
				run(t, "uart", grant)
			})
			for _, test := range []struct{ name, kind string }{
				{"localpipe", "pipe"}, {"mailslot", "queue"}, {"region", "shared"}, {"permit", "semaphore"},
			} {
				t.Run(test.name, func(t *testing.T) {
					endpoint := "hapanta_" + test.name + strconv.Itoa(os.Getpid())
					run(t, test.name, "ipc="+test.kind+":"+endpoint)
				})
			}
			t.Run("files", func(t *testing.T) {
				run(t, "manage", "files=manage:"+root)
				if got := string(read(t, filepath.Join(root, "result"))); got != "ABCde" {
					t.Fatal(got)
				}
			})
			t.Run("grants", func(t *testing.T) {
				for _, access := range []string{"read:", "replace:", "rw:"} {
					dir := t.TempDir()
					path := save(t, filepath.Join(dir, "keep"), "keep")
					run(t, "denied", "files="+access+dir)
					if string(read(t, path)) != "keep" {
						t.Fatal("ungranted write")
					}
				}
			})
			t.Run("batch replacement", func(t *testing.T) {
				dir := t.TempDir()
				exe := env.build(t, "library/tests/fixtures/system/batchwrite.hap", "batchwrite",
					append([]string{"--grant", "files=manage:" + dir}, flags...)...)
				env.success(t, exe, "", "")
				for name, want := range map[string]string{"a": "after", "data/bytes": "\x00\xff", "empty": ""} {
					if got := string(read(t, filepath.Join(dir, name))); got != want {
						t.Fatalf("%s = %q, want %q", name, got, want)
					}
				}
				if entries, err := os.ReadDir(dir); err != nil || len(entries) != 3 {
					t.Fatalf("unexpected output or staging leak: %v, %v", entries, err)
				}
			})
			t.Run("scopes", func(t *testing.T) {
				dir := t.TempDir()
				run(t, "scopes", "files=manage:"+dir)
				entries, err := os.ReadDir(dir)
				if err != nil || len(entries) != 0 {
					t.Fatal(entries, err)
				}
			})
			t.Run("host", func(t *testing.T) {
				options := append([]string{"--grant", "stdout", "--grant", "system", "--grant", "user", "--grant", "terminal", "--grant", "lifecycle"}, flags...)
				exe := env.build(t, "library/tests/fixtures/system/host.hap", "host", options...)
				platform := runtime.GOOS
				if platform == "darwin" {
					platform = "macos"
				}
				env.success(t, exe, "", platform+"/shutdown")
			})
			t.Run("loopback", func(t *testing.T) {
				listener, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
				if err != nil {
					t.Fatal(err)
				}
				defer listener.Close()
				fixture := "library/tests/fixtures/network/loopback.hap"
				build := func(name, addr string) string {
					opts := append([]string{"--grant", "argv", "--grant", "network=connect:" + addr + ";ms=5000"}, flags...)
					return env.build(t, fixture, name, opts...)
				}
				port := strconv.Itoa(listener.Addr().(*net.TCPAddr).Port)
				fixed := build("fixed", listener.Addr().String())
				env.invoke(t, fixed, "", 0, port, "fixed")
				dynamic := build("dynamic", "127.0.0.1:*")
				go func() {
					conn, err := listener.Accept()
					if err != nil {
						return
					}
					defer conn.Close()
					conn.SetDeadline(time.Now().Add(5 * time.Second))
					io.CopyN(conn, conn, 1)
				}()
				env.invoke(t, dynamic, "", 0, port, "dynamic")
			})
			t.Run("pipes", func(t *testing.T) {
				path := env.write(t, `⎕ Bulk env ←
    data ← (b"x")[0 × ⍳ 65536]
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write data
    ⟨bytes: got⟩ ↞ ⎕ env.stdin std.io.ReadAll 65536
    got ≢ data : 3
    0

⎕ Client env ←
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write b"question\n"
    ⟨bytes: data⟩ ↞ ⎕ env.stdin std.io.ReadAll 16
    data ≢ b"answer" : 4
    0

⎕ Main env ⇐
    env.argv[0] ≡ "client" : ⎕ Client env
    env.argv[0] ≡ "bulk" : ⎕ Bulk env
    line ← ⎕ std.io.console.ReadLine ⟨⟩
    line ≢ "question" : 2
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write b"answer"
    17
`)
				opts := append([]string{"--grant", "stdin", "--grant", "stdout", "--grant", "argv"}, flags...)
				child := env.build(t, path, "peer", opts...)
				run(t, "pipes", "spawn="+child)
				if runtime.GOOS == "windows" {
					run(t, "connected", "spawn=set|server|"+child+"||client|"+child+"|"+root)
				}
			})
		})
	}
	t.Run("containment", func(t *testing.T) {
		env := installed(t)
		root := directory(t, env.work, "private")
		outside := save(t, filepath.Join(env.work, "outside"), "unchanged")
		if err := os.Link(outside, filepath.Join(root, "alias")); err != nil {
			t.Fatal(err)
		}
		path := env.write(t, `⎕ Main env ⇐
    ⟨openFailed: _⟩ ↞ ⎕ env.files std.io.fs.Truncate ⟨path: "alias", size: 0⟩
    ⟨openFailed: _⟩ ↞ ⎕ env.files std.io.fs.Append ⟨path: "alias", bytes: b"bad"⟩
    ⟨permissionsFailed: _⟩ ↞ ⎕ env.files std.io.fs.Permissions ⟨path: "alias", readOnly: true⟩
    ⟨badPath: _⟩ ↞ ⎕ env.files std.io.fs.Rename ⟨path: "alias", name: "../outside"⟩
    ⟨badPath: _⟩ ↞ ⎕ env.files std.io.fs.Move ⟨from: "alias", to: "../other"⟩
    0
`)
		env.success(t, env.build(t, path, "links", "--grant", "files=manage:"+root), "", "")
		if string(read(t, outside)) != "unchanged" {
			t.Fatal("modified file outside root")
		}
	})
	t.Run("fault cleanup", func(t *testing.T) {
		env := installed(t)
		root := t.TempDir()
		path := env.write(t, `⎕ Main env ⇐
    ⎕ Fail dir ←
        ⟨written: _⟩ ↞ ⎕ env.files std.io.fs.Append ⟨path: (dir , "/data"), bytes: b"value"⟩
        ↯ "temporary consumer failed"
    ⎕ env.files std.io.fs.WithTempDirectory ⟨run: Fail⟩
`)
		exe := env.build(t, path, "fault", "--grant", "files=manage:"+root)
		env.fails(t, exe, "", "temporary consumer failed")
		if entries, err := os.ReadDir(root); err != nil || len(entries) != 0 {
			t.Fatal(entries, err)
		}
	})
	t.Run("installed examples", func(t *testing.T) {
		env := installed(t)
		blocks := guideListings(t, env.libraryGuide("system/operations.md"))
		var programs, checks []string
		for _, src := range blocks {
			if strings.HasPrefix(strings.TrimSpace(src), "⎕ Main ") {
				programs = append(programs, src)
			} else {
				checks = append(checks, src)
			}
		}
		if len(programs) != 2 || len(checks) != 4 {
			t.Fatalf("expected 2 system applications and 4 checks, got %d and %d", len(programs), len(checks))
		}
		for _, mode := range bothModes {
			for _, src := range programs {
				flags := append([]string{"--force", "--grant", "files=manage:" + t.TempDir()}, mode...)
				exe := env.build(t, env.write(t, src), "example", flags...)
				env.success(t, exe, "", "")
			}
			for _, src := range checks {
				env.test(t, env.write(t, src), 1, mode...)
			}
		}
	})
	t.Run("watch", func(t *testing.T) {
		env := installed(t)
		dir := t.TempDir()
		src := env.write(t, `⎕ Main env ⇐
    ⟨changes: events⟩ ↞ ⎕ env.files std.io.fs.Watch ⟨path: ⟨⟩, timeoutMs: 5000⟩
    _ ← ⎕ std.io.console.Print events[0].name
    0
`)
		exe := env.build(t, src, "watch", "--grant", "stdout", "--grant", "files=read:"+dir)
		stop := make(chan struct{})
		done := make(chan struct{})
		go func() {
			defer close(done)
			ticker := time.NewTicker(60 * time.Millisecond)
			defer ticker.Stop()
			for {
				select {
				case <-stop:
					return
				case <-ticker.C:
					if os.WriteFile(filepath.Join(dir, "change"), []byte("ok"), 0600) != nil {
						return
					}
				}
			}
		}()
		defer func() { close(stop); <-done }()
		env.success(t, exe, "", "change")
	})
	t.Run("zip", func(t *testing.T) {
		env := installed(t)
		src := env.write(t, `⎕ Main env ⇐
    entry ← ⟨path: "dir/α", bytes: b"alpha alpha alpha alpha alpha"⟩
    packed ← (std.io.archive.Create [⊂ entry]).bytes
    input ← (std.bytes.Unhex env.argv[0]).bytes
    result ← 100 std.io.archive.Extract input
    result ≢ ⟨entries: [⊂ entry]⟩ : 2
    _ ← ⎕ std.io.console.Print std.bytes.Hex packed
    0
`)
		exe := env.build(t, src, "zip", "--grant", "argv", "--grant", "stdout")
		var data bytes.Buffer
		z := zip.NewWriter(&data)
		f, err := z.Create("dir/α")
		if err != nil {
			t.Fatal(err)
		}
		const content = "alpha alpha alpha alpha alpha"
		if _, err = io.WriteString(f, content); err != nil {
			t.Fatal(err)
		}
		if err = z.Close(); err != nil {
			t.Fatal(err)
		}
		out, _ := env.invoke(t, exe, "", 0, hex.EncodeToString(data.Bytes()))
		packet, err := hex.DecodeString(strings.TrimSpace(out))
		if err != nil {
			t.Fatal(err)
		}
		zr, err := zip.NewReader(bytes.NewReader(packet), int64(len(packet)))
		if err != nil || len(zr.File) != 1 || zr.File[0].Name != "dir/α" {
			t.Fatal(err)
		}
		body, err := zr.File[0].Open()
		if err != nil {
			t.Fatal(err)
		}
		defer body.Close()
		got, err := io.ReadAll(body)
		if err != nil || string(got) != content {
			t.Fatal(string(got), err)
		}
	})
}
