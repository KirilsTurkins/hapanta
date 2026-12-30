package app

import (
	"bytes"
	"compress/flate"
	"compress/gzip"
	"compress/zlib"
	"encoding/hex"
	"io"
	"strings"
	"testing"
)

// Read streams from the public Hapanta encoders with independent readers.
// The payload crosses both a DEFLATE window and a stored-block boundary.
func testCompression(t *testing.T) {
	file := source(t, `⎕ Main env ⇐
    data ← , [5000] ▽ 1‿16 ⍴ b"abcdefghij000000"
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex std.compress.deflate.Encode data
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex std.compress.zlib.Encode data
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex std.compress.gzip.Encode data
    0
`)
	streams := strings.Fields(run(t, "run", file, "--grant", "stdout"))
	if len(streams) != 3 {
		t.Fatalf("got %d streams", len(streams))
	}
	want := bytes.Repeat([]byte("abcdefghij000000"), 5000)
	for i, name := range []string{"deflate", "zlib", "gzip"} {
		t.Run(name, func(t *testing.T) {
			data, err := hex.DecodeString(streams[i])
			if err != nil {
				t.Fatal(err)
			}
			src := bytes.NewReader(data)
			var reader io.ReadCloser
			switch name {
			case "deflate":
				reader = flate.NewReader(src)
			case "zlib":
				reader, err = zlib.NewReader(src)
			case "gzip":
				reader, err = gzip.NewReader(src)
			}
			if err != nil {
				t.Fatal(err)
			}
			got, err := io.ReadAll(io.LimitReader(reader, int64(len(want)+1)))
			if closeErr := reader.Close(); closeErr != nil {
				t.Fatal(closeErr)
			}
			if err != nil || src.Len() != 0 || !bytes.Equal(got, want) {
				t.Fatalf("decoded %d bytes, %d trailing compressed bytes, error %v", len(got), src.Len(), err)
			}
		})
	}
}
