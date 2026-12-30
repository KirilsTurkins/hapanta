package main

import (
	"bytes"
	"syscall"
	"testing"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

// Only the test process and the children it starts inherit this temporary
// affinity. Neither Windows configuration nor the publisher changes.
func cpuDomain(t *testing.T) (uintptr, func(uintptr)) {
	t.Helper()
	h, err := syscall.GetCurrentProcess()
	if err != nil {
		t.Fatal(err)
	}
	k := platform.DLL("kernel32.dll")
	var original, system uintptr
	ok, _, err := k.NewProc("GetProcessAffinityMask").Call(uintptr(h), uintptr(unsafe.Pointer(&original)), uintptr(unsafe.Pointer(&system)))
	if ok == 0 {
		t.Fatal(err)
	}
	if original == 0 || original&(original-1) == 0 {
		t.Skip("requires a second logical CPU")
	}
	change := k.NewProc("SetProcessAffinityMask")
	return original, func(mask uintptr) {
		t.Helper()
		if ok, _, err := change.Call(uintptr(h), mask); ok == 0 {
			t.Fatal(err)
		}
	}
}

func TestLauncherChangedCPUSet(t *testing.T) {
	f := newFixture(t)
	original, set := cpuDomain(t)
	f.pack(t, "1.0.0")
	wide := f.invoke(t, "prepare", "", "--allow-unsigned", "--grant", "argv")
	f.launch(t, wide, "1.0.0")
	if wide.Native.Affinity != uint64(original) {
		t.Fatal("launcher did not use all allowed CPUs")
	}
	fromWide := f.pack(t, "2.0.0")
	rejectStart := func() {
		t.Helper()
		out := command(t, wide.Path, f.env, false, "test")
		if !bytes.Contains(out, []byte("Execution domain changed")) {
			t.Fatalf("startup guard: %.2048s", out)
		}
	}
	single := original & -original
	set(single)
	defer set(original)
	// The contents must not depend on either the physical project
	// directory or the capabilities available to the publisher.
	fromNarrow := publishFixture(t, "2.0.0")
	if !bytes.Equal(contents(t, fromWide), contents(t, fromNarrow)) {
		t.Fatal("publisher CPU set or source directory changed HIR")
	}
	rejectStart()
	// The same launcher works in both domains. A stale rollback target
	// must be refused without disturbing the current generation.
	narrow := f.invoke(t, "prepare", "", "--allow-unsigned", "--grant", "argv")
	f.launch(t, narrow, "2.0.0")
	if narrow.Native.Affinity != uint64(single) {
		t.Fatal("compiler retained publisher affinity")
	}
	f.invoke(t, "rollback", "domain changed", "--allow-unsigned", "--grant", "argv")
	f.launch(t, narrow, "2.0.0")
	set(original)
	rejectStart()
	repaired := f.invoke(t, "repair", "", "--allow-unsigned", "--grant", "argv")
	f.launch(t, repaired, "2.0.0")
	if repaired.Native.Affinity != wide.Native.Affinity || repaired.Identity != narrow.Identity || repaired.Native.SHA256 == narrow.Native.SHA256 {
		t.Fatal("repair did not recompile the same release in the new domain")
	}
	restored := f.invoke(t, "rollback", "", "--allow-unsigned", "--grant", "argv")
	if restored.Native.SHA256 != wide.Native.SHA256 {
		t.Fatal("incorrect rollback image")
	}
	f.launch(t, restored, "1.0.0")
}
