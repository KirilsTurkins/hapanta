package app

import (
	"crypto/md5"
	"encoding/hex"
	"fmt"
	"os"
	"strings"
	"testing"
)

// These calls deliberately cross application, provider and codec boundaries.
// The vault name is unique to this test. Never request an existing credential.
func TestHostServices(t *testing.T) {
	for k, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", k), func(t *testing.T) {
			env := installed(t)
			name := fmt.Sprintf("hapanta-test-missing-%d-%d", os.Getpid(), k)
			src := env.write(t, `⎕ Unexpected _ ← ⟨unexpected: ⟨⟩⟩
⎕ Main env ⇐
    ⟨limit: _⟩ ↞ ⎕ env.entropy std.crypto.entropy.Bytes 65537
    ⟨bytes: empty⟩ ↞ ⎕ env.entropy std.crypto.entropy.Bytes 0
    0 ≢ ≢ empty : 1
    ⟨bytes: first⟩ ↞ ⎕ env.entropy std.crypto.entropy.Bytes 65536
    ⟨bytes: second⟩ ↞ ⎕ env.entropy std.crypto.entropy.Bytes 65536
    (first ≡ second) ∨ (65536 ≢ ≢ first) ∨ 65536 ≢ ≢ second : 2
    ⟨unavailable: _⟩ ↞ ⎕ env.vault std.crypto.secret.WithSecret ⟨name: "ungranted", run: Unexpected⟩
    ⟨unavailable: _⟩ ↞ ⎕ env.vault std.crypto.secret.WithSecret ⟨name: env.argv[0], run: Unexpected⟩
    0
`)
			flags := append([]string{"--grant", "entropy", "--grant", "vault=" + name, "--grant", "argv"}, mode...)
			app := env.build(t, src, "services", flags...)
			output, errors := env.invoke(t, app, "", 0, name)
			if output != "" || errors != "" {
				t.Fatal(output, errors)
			}
			env.test(t, "library/tests/cases/security/crypto.hap", 9, mode...)
		})
	}
}

// Verify the PCM digest stored in the FLAC STREAMINFO block against Go,
// in addition to decoding the same frames in Hapanta.
func TestHostFLAC(t *testing.T) {
	const program = `⎕ Main env ⇐
    pcm ← (std.bytes.Unhex env.argv[0]).bytes
    original ← ⟨rate: 44100, channels: 2, bits: 16, pcm: pcm⟩
    ⟨bytes: data⟩ ↞ std.media.flac.Encode original
    ⟨audio: restored⟩ ↞ std.media.flac.Decode data
    restored ≢ original : 1
    _ ← ⎕ std.io.console.Print std.bytes.Hex 16 ↑ 26 ↓ data
    0
`
	for k, mode := range bothModes {
		env := installed(t)
		app := env.build(t, env.write(t, program), fmt.Sprintf("lossless%d", k), append([]string{"--grant", "stdout", "--grant", "argv"}, mode...)...)
		for _, n := range []int{4, 12, 56, 64, 68, 256, 1024} {
			data := make([]byte, n)
			for i := range data {
				data[i] = byte(i*67 + 23)
			}
			got, errors := env.invoke(t, app, "", 0, hex.EncodeToString(data))
			if errors != "" || strings.TrimSpace(got) != fmt.Sprintf("%x", md5.Sum(data)) {
				t.Fatalf("PCM bytes %d: %s %s", n, got, errors)
			}
		}
	}
}
