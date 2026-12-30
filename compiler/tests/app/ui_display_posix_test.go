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
	"runtime"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Use a separate X server for clipboard checks. It chooses a free
// display and reports it on a separate pipe. Only the hidden fixture
// and its driver use that display. Never use a user's clipboard.
func privateXDisplay(t *testing.T) string {
	t.Helper()
	const path = "/usr/bin/Xvfb"
	if _, err := os.Stat(path); os.IsNotExist(err) {
		return ""
	}
	r, w, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	defer r.Close()
	server := exec.Command(path, "-displayfd", "3", "-nolisten", "tcp", "-noreset", "-screen", "0", "1024x768x24")
	server.ExtraFiles = []*os.File{w}
	server.Stderr = os.Stderr
	err = server.Start()
	w.Close()
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() {
		_ = server.Process.Signal(os.Interrupt)
		_ = server.Wait()
	})
	if err := r.SetReadDeadline(time.Now().Add(10 * time.Second)); err != nil {
		t.Fatal(err)
	}
	line, err := bufio.NewReader(r).ReadString('\n')
	if err != nil {
		t.Fatalf("Xvfb did not open a display: %v", err)
	}
	n, err := strconv.Atoi(strings.TrimSpace(line))
	if err != nil || n < 0 {
		t.Fatalf("Xvfb returned %q", line)
	}
	t.Logf("Using Xvfb display %d", n)
	return fmt.Sprintf(":%d", n)
}

func x11Driver(t *testing.T, env installation, driver string) {
	t.Helper()
	base := filepath.Join(env.root, "compiler", "tests", "desktop")
	output, err := exec.Command("/usr/bin/c++", "-std=c++20", "-I"+filepath.Join(env.root, "runtime"),
		filepath.Join(base, "x11.cpp"), "-ldl", "-o", driver).CombinedOutput()
	if err != nil {
		t.Fatalf("X11 input driver %v\n%s", err, output)
	}
}

// Keep the event source outside the runtime and link the exact object
// produced by the same program and optimization level as a normal build.
func appkitDriver(t *testing.T, env installation, source, obj, driver string) {
	t.Helper()
	base := filepath.Join(env.root, "compiler", "tests", "desktop")
	toolchain := filepath.Dir(tool(t))
	output, err := exec.Command("/usr/bin/clang++", "-std=c++20", "-fobjc-arc",
		filepath.Join(base, source), obj, filepath.Join(toolchain, "libhap_core.a"),
		filepath.Join(toolchain, "libhap_shapes.a"), "-Wl,-dead_strip", "-framework", "AppKit", "-framework", "CoreFoundation", "-framework", "IOKit", "-framework", "Security",
		"-framework", "Foundation", "-o", driver).CombinedOutput()
	if err != nil {
		t.Fatalf("AppKit input driver %v\n%s", err, output)
	}
}

func runDisplay(t *testing.T, binary, driver, screen, title, want string, args ...string) {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 25*time.Second)
	defer cancel()
	app := exec.CommandContext(ctx, binary, args...)
	if runtime.GOOS == "linux" {
		app.Env = append(os.Environ(), "DISPLAY="+screen)
	}
	var stdout, stderr bytes.Buffer
	app.Stdout, app.Stderr = &stdout, &stderr
	if err := app.Start(); err != nil {
		t.Fatal(err)
	}
	if runtime.GOOS == "linux" {
		events := exec.CommandContext(ctx, driver, title)
		events.Env = app.Env
		if title == "Workspace" || strings.HasSuffix(title, " clipboard") {
			events.Env = append(events.Env, "HAPANTA_TEST_PRIVATE_DISPLAY="+screen)
		}
		out, err := events.CombinedOutput()
		if err != nil {
			cancel()
			status := app.Wait()
			t.Fatalf("input delivery %v, window %v\n%s\n%s", err, status, out, stderr.String())
		}
	}
	if err := app.Wait(); err != nil || strings.TrimSpace(stdout.String()) != want || (runtime.GOOS == "linux" && stderr.Len() != 0) {
		t.Fatalf("native input %v, stdout %q, stderr %q", err, stdout.String(), stderr.String())
	}
}

// Both backends use an ordinary, hidden window. The Mac driver posts its
// events from inside that process so it never needs accessibility permission.
// The Linux driver addresses only the window bearing this test's nonce.
func TestUIDisplay(t *testing.T) {
	env := installed(t)
	input := fixture(t, "fixtures/ui/interaction")
	driver := filepath.Join(env.work, "events")
	var display, isolated string
	if runtime.GOOS == "linux" {
		isolated = privateXDisplay(t)
		display = os.Getenv("DISPLAY")
		if display == "" {
			display = isolated
		}
		x11Driver(t, env, driver)
	}
	for k, mode := range bothModes {
		t.Run(fmt.Sprint(k), func(t *testing.T) {
			obj := filepath.Join(env.work, fmt.Sprintf("view%d.o", k))
			exe := env.build(t, input, fmt.Sprintf("view%d", k), append([]string{
				"--object", obj, "--grant", "window=hidden", "--grant", "argv", "--grant", "stdout"}, mode...)...)
			title := "Hapanta input " + filepath.Base(t.TempDir()) + fmt.Sprintf(" %d %d", os.Getpid(), k)
			if runtime.GOOS == "linux" {
				// A window grant on a headless host has a recoverable result.
				result := command{dir: env.root, env: []string{"DISPLAY="}, exit: 1}.execute(t, exe, title)
				requireText(t, string(result.stderr), "unavailable")
				if display == "" {
					t.Log("Headless host. Run with an X11 display to exercise hidden input.")
					return
				}
			} else {
				// Link the same application object with an AppKit event source.
				appkitDriver(t, env, "appkit.mm", obj, driver)
				exe = driver
			}
			runDisplay(t, exe, driver, display, title, "2|Ax|0|true|true|z\nbeta", title)
			runDisplay(t, exe, driver, display, title+" serial", "3", title+" serial", "serial")
			runDisplay(t, exe, driver, display, title+" words", "x—north\ny\nalpha—", title+" words", "words")
			runDisplay(t, exe, driver, display, title+" wrap", "true", title+" wrap", "wrap")
			runDisplay(t, exe, driver, display, title+" order", "xבג 4y", title+" order", "order")
			// The initial selection survives a sort. Page Down after a resize
			// advances by the two rows that fit, even on a scaled display.
			const rowLog = "113|114|113|111"
			runDisplay(t, exe, driver, display, title+" rows", rowLog, title+" rows", "rows")
			t.Run("reader", func(t *testing.T) {
				const want = "Á👋 x.\nTwo.|Probe|6"
				if runtime.GOOS == "darwin" {
					runDisplay(t, exe, driver, display, title+" reader", want, title+" reader", "reader")
					return
				}
				if isolated == "" {
					t.Skip("AT-SPI test needs a private X display")
				}
				var binary string
				build := func() string {
					if binary == "" {
						binary = env.build(t, input, fmt.Sprintf("reader%d", k), append([]string{"--grant", "window", "--grant", "argv", "--grant", "stdout"}, mode...)...)
					}
					return binary
				}
				linuxReader(t, isolated, driver, title, "reader", want, build)
				linuxReader(t, isolated, driver, title, "rows", rowLog, build)
			})
			if isolated != "" {
				services := env.build(t, fixture(t, "fixtures/ui/services"), fmt.Sprintf("clipboard%d", k),
					append([]string{"--grant", "argv", "--grant", "stdout", "--grant", "picker",
						"--grant", "clipboard", "--grant", "window=hidden"}, mode...)...)
				runDisplay(t, services, driver, isolated, title+" clipboard", "Ready|Written 8|Riga ★|Limited 1", title+" clipboard")
			}
		})
	}
}

// Exercise a generated desktop workspace on a private X server or in
// its own hidden AppKit process. Only the window grant is required.
func TestUIDesktopProjects(t *testing.T) {
	env := installed(t)
	dir := t.TempDir()
	project := filepath.Join(dir, "My Application")
	args := []string{"new", "desktop", project}
	env.compiler(t, args...)
	requireText(t, reject(t, args...), "destination already exists")
	for _, asset := range []string{"main.hap", "resources/app-icon.svg"} {
		sameFileContents(t, filepath.Join(env.root, "tools", "starters", "templates", "desktop", asset), filepath.Join(project, asset))
	}
	if entries, err := os.ReadDir(dir); err != nil || len(entries) != 1 {
		t.Fatalf("unexpected files after generating the starter: %v %v", entries, err)
	}

	var screen string
	driver := filepath.Join(env.work, "starter-driver")
	grant := "window"
	if runtime.GOOS == "linux" {
		screen = privateXDisplay(t)
		if screen != "" {
			x11Driver(t, env, driver)
		}
	} else {
		grant = "window=hidden"
	}
	for k, mode := range bothModes {
		name := fmt.Sprintf("starter%d", k)
		t.Run(name, func(t *testing.T) {
			env.test(t, project, 3, mode...)
			obj := filepath.Join(env.work, name+".o")
			binary := env.build(t, project, name, append([]string{"--grant", grant, "--object", obj}, mode...)...)
			if runtime.GOOS == "darwin" {
				appkitDriver(t, env, "starter.mm", obj, driver)
				binary = driver
			} else if screen == "" {
				t.Log("Install Xvfb for the private starter display test.")
				return
			}
			runDisplay(t, binary, driver, screen, "Workspace", "")
		})
	}
}
