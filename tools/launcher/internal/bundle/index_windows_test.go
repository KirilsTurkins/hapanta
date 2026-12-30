package bundle

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"hapanta.local/checks/tools/launcher/internal/compiler"
)

func sampleIndex() Index {
	digest := hash([]byte("fixture"))
	idx := Index{Format: 2, Deployment: "desktop", Protocol: compiler.Protocol, Architecture: "windows-amd64",
		ID: "Example.Test", Version: "1.2.3", Identity: digest, Development: true, Profile: "core"}
	for i := range names {
		idx.Components = append(idx.Components, Component{ID: indexID + i + 1, Bytes: 48, Packed: 31, Digest: digest, Compressed: digest})
	}
	return idx
}

func TestIndex(t *testing.T) {
	encode := func(idx Index) []byte {
		data, err := json.Marshal(idx)
		if err != nil {
			t.Fatal(err)
		}
		return data
	}
	good := encode(sampleIndex())
	idx, err := parse(good)
	if err != nil {
		t.Fatal(err)
	}
	m := compiler.Manifest{ID: idx.ID, Version: idx.Version, Identity: idx.Identity}
	if err := idx.Check(m); err != nil {
		t.Fatal(err)
	}
	m.Version = "2.0.0"
	if idx.Check(m) == nil {
		t.Fatal("accepted a different release version")
	}
	for _, data := range [][]byte{
		good[:len(good)-1], append(bytes.Clone(good), '\n'),
		bytes.Replace(good, []byte(`"format":2`), []byte(`"format":2,"format":2`), 1),
		bytes.Replace(good, []byte(`"format":2`), []byte(`"other":true,"format":2`), 1),
		bytes.Repeat([]byte{' '}, (16<<10)+1),
	} {
		if _, err := parse(data); err == nil {
			t.Error("accepted a noncanonical index")
		}
	}
	for i, change := range []func(*Index){
		func(x *Index) { x.Architecture = "windows-arm64" },
		func(x *Index) { x.Protocol++ },
		func(x *Index) { x.Deployment = "generic" },
		func(x *Index) { x.ID = "COM1.new" },
		func(x *Index) { x.ID = "../outside" },
		func(x *Index) { x.ID = "a.exe:other" },
		func(x *Index) { x.ID = "A..B" },
		func(x *Index) { x.Identity = strings.ToUpper(x.Identity) },
		func(x *Index) { x.Profile = "generic" },
		func(x *Index) { x.Development = false },
		func(x *Index) { x.Publisher = x.Identity },
		func(x *Index) { x.Components = x.Components[:2] },
		func(x *Index) { x.Components[0].ID++ },
		func(x *Index) { x.Components[0].Packed = maxTool + 1 },
		func(x *Index) { x.Components[1].Bytes = maxSize + 1 },
		func(x *Index) { x.Components[1].Packed = maxSize },
		func(x *Index) { x.Components[1].Packed = -1 },
		func(x *Index) { x.Components[2].Digest = "" },
		func(x *Index) { x.Components[2].Compressed = "bad" },
	} {
		x := sampleIndex()
		change(&x)
		if _, err := parse(encode(x)); err == nil {
			t.Errorf("accepted incorrect index %d", i)
		}
	}
}

func TestEarlyCancellationAndExclusiveFiles(t *testing.T) {
	dir := t.TempDir()
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if _, err := sampleIndex().Stage(ctx, dir); !errors.Is(err, context.Canceled) {
		t.Fatal(err)
	}
	staged := &Files{}
	defer staged.Close()
	path := filepath.Join(dir, compiler.Application)
	data := []byte("locked fixture")
	if err := staged.write(path, data, hash(data)); err != nil {
		t.Fatal(err)
	}
	if os.WriteFile(path, []byte("replacement"), 0600) == nil || os.Remove(path) == nil {
		t.Fatal("staged input changed while held")
	}
	staged.Close()
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
}

func TestRejectUnsignedPublisher(t *testing.T) {
	path, err := os.Executable()
	if err != nil {
		t.Fatal(err)
	}
	// Go creates the test binary locally without an Authenticode signature.
	if err := verifyPublisher(path, hash([]byte("example"))); err == nil {
		t.Error("accepted an unsigned image as a verified launcher")
	}
}

// A test machine may supply a known signed SDK image and its independently
// recorded leaf digest. This exercises the real WinVerifyTrust adapter
// without asking for access to a publisher's private key or changing trust.
func TestWindowsSigner(t *testing.T) {
	path, expected := os.Getenv("HAP_TEST_PUBLIC_IMAGE"), os.Getenv("HAP_TEST_PUBLIC_SIGNER")
	if path == "" && expected == "" {
		t.Skip("requires a signed public test image")
	}
	if !filepath.IsAbs(path) || !digest(expected) {
		t.Fatal("invalid public signer test inputs")
	}
	if err := verifyPublisher(path, expected); err != nil {
		t.Fatal(err)
	}
	if err := verifyPublisher(path, hash([]byte("different publisher"))); err == nil {
		t.Fatal("accepted the wrong publisher for a trusted image")
	}
}
