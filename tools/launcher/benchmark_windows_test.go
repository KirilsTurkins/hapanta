package main

import (
	"bytes"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"sort"
	"testing"
	"time"
)

// Measure complete Windows process lifetimes, including process creation,
// validation, a real resource lookup and the wait for exit. Building the
// portable download and cleaning up temporary profiles are outside timing.
func BenchmarkApplicationStartup(b *testing.B) {
	if *toolchain == "" {
		b.Skip("requires -toolchain")
	}
	hir := publishFixture(b, "1.0.0")
	bundle := func(policy string) *fixture {
		f := destinationFixture(b, "Demo")
		command(b, filepath.Join(*toolchain, "hapanta.exe"), nil, true, "bundle", hir, "--allow-unsigned", "--deployment", policy, "-o", f.launcher)
		return f
	}
	desktop, managed := bundle("desktop"), bundle("managed")
	if err := os.Remove(hir); err != nil {
		b.Fatal(err)
	}
	prepare := func(t testing.TB, f *fixture) string {
		raw := command(t, f.launcher, f.env, true, "--hapanta", "prepare", "--quiet", "--allow-unsigned", "--root", f.destination, "--grant", "argv")
		var reply response
		if err := json.Unmarshal(raw, &reply); err != nil || reply.Path == "" || len(reply.Warnings) != 0 {
			t.Fatalf("prepare: %v %.512s", err, raw)
		}
		return reply.Path
	}
	check := func(t testing.TB, out []byte) {
		if !bytes.Equal(bytes.TrimSpace(out), []byte("1.0.0")) {
			t.Fatalf("unexpected output %.512s", out)
		}
	}
	bench := func(name string, run func(*testing.B, int)) {
		b.Run(name, func(b *testing.B) {
			elapsed := make([]time.Duration, b.N)
			b.ResetTimer()
			for i := 0; i < b.N; i++ {
				start := time.Now()
				run(b, i)
				elapsed[i] = time.Since(start)
			}
			b.StopTimer()
			sort.Slice(elapsed, func(i, j int) bool { return elapsed[i] < elapsed[j] })
			b.ReportMetric(float64(elapsed[len(elapsed)/2])/float64(time.Millisecond), "median-ms")
		})
	}
	root := b.TempDir()
	cold := *desktop
	invocation := 0
	bench("DesktopFirst", func(b *testing.B, i int) {
		invocation++
		cold.destination = filepath.Join(root, fmt.Sprintf("run-%d-%d", invocation, i))
		check(b, command(b, cold.launcher, cold.env, true, cold.runArgs(true, "sample")...))
	})
	desktopNative := prepare(b, desktop)
	bench("DesktopCached", func(b *testing.B, _ int) {
		check(b, command(b, desktop.launcher, desktop.env, true, desktop.runArgs(false, "sample")...))
	})
	bench("DesktopNative", func(b *testing.B, _ int) {
		check(b, command(b, desktopNative, desktop.env, true, "sample"))
	})
	managedNative := prepare(b, managed)
	bench("ManagedNative", func(b *testing.B, _ int) {
		check(b, command(b, managedNative, managed.env, true, "sample"))
	})
}
