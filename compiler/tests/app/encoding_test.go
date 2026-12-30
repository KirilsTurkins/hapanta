package app

import (
	"bytes"
	"compress/zlib"
	"encoding/base64"
	"encoding/binary"
	"fmt"
	"hash/crc32"
	"image"
	"image/png"
	"io"
	"math/rand"
	"path/filepath"
	"regexp"
	"testing"
)

func inflateFrame(t *testing.T, data []byte, n int) []byte {
	t.Helper()
	r := bytes.NewReader(data)
	z, err := zlib.NewReader(r)
	if err != nil {
		t.Fatal(err)
	}
	raw, err := io.ReadAll(io.LimitReader(z, int64(n)+1))
	if err != nil {
		t.Fatal(err)
	}
	if err = z.Close(); err != nil {
		t.Fatal(err)
	}
	if len(raw) != n || r.Len() != 0 {
		t.Fatalf("expected %d expanded bytes, got %d with %d trailing compressed bytes", n, len(raw), r.Len())
	}
	return raw
}
func imageData(t *testing.T, line []byte) []byte {
	t.Helper()
	data, err := base64.StdEncoding.Strict().DecodeString(string(line))
	if err != nil {
		t.Fatal(err)
	}
	return data
}

// Check the encoder's exact profile, then ask a separate PNG reader to
// reconstruct every original pixel, including RGB under zero opacity.
func verifyPNG(t *testing.T, data []byte, w, h int, pixels []byte) {
	t.Helper()
	if !bytes.HasPrefix(data, []byte("\x89PNG\r\n\x1a\n")) {
		t.Fatal("missing PNG signature")
	}
	chunks := data[8:]
	for _, name := range []string{"IHDR", "IDAT", "IEND"} {
		if len(chunks) < 12 {
			t.Fatalf("truncated %s", name)
		}
		n := int(binary.BigEndian.Uint32(chunks))
		if n > len(chunks)-12 || string(chunks[4:8]) != name {
			t.Fatalf("expected %s chunk", name)
		}
		if crc32.ChecksumIEEE(chunks[4:8+n]) != binary.BigEndian.Uint32(chunks[8+n:]) {
			t.Fatalf("incorrect %s checksum", name)
		}
		payload := chunks[8 : 8+n]
		switch name {
		case "IHDR":
			if n != 13 || int(binary.BigEndian.Uint32(payload)) != w || int(binary.BigEndian.Uint32(payload[4:])) != h ||
				!bytes.Equal(payload[8:], []byte{8, 6, 0, 0, 0}) {
				t.Fatalf("invalid RGBA header for %dx%d", w, h)
			}
		case "IDAT":
			stride := 4*w + 1
			raw := inflateFrame(t, payload, stride*h)
			for i := 0; i < len(raw); i += stride {
				if raw[i] > 2 {
					t.Fatalf("filter %d at row %d", raw[i], i/stride)
				}
			}
		case "IEND":
			if n != 0 {
				t.Fatal("nonempty IEND")
			}
		}
		chunks = chunks[n+12:]
	}
	if len(chunks) != 0 {
		t.Fatal("trailing bytes in PNG")
	}
	reader := bytes.NewReader(data)
	decoded, err := png.Decode(reader)
	if err != nil {
		t.Fatal(err)
	}
	rgba, ok := decoded.(*image.NRGBA)
	if !ok || rgba.Bounds() != image.Rect(0, 0, w, h) || rgba.Stride != 4*w || !bytes.Equal(rgba.Pix, pixels) {
		t.Fatalf("pixel mismatch for %dx%d image (%T)", w, h, decoded)
	}
}

func TestStandardEncoding(t *testing.T) {
	t.Run("compression", testCompression)
	t.Run("streams", func(t *testing.T) {
		rng := rand.New(rand.NewSource(4129))
		random := func(n int) []byte { b := make([]byte, n); _, _ = rng.Read(b); return b }
		var streams [][]byte
		var request []byte
		be := binary.BigEndian
		submit := func(op byte, data []byte) {
			request = be.AppendUint32(request, uint32(1+len(data)))
			request = append(request, op)
			request = append(request, data...)
		}
		include := func(data []byte) {
			streams = append(streams, data)
			submit('Z', data)
		}
		pair := func(n int) { include(random(n)); include(bytes.Repeat([]byte{'Z'}, n)) }
		for n := 0; n < 270; n++ {
			pair(n)
		}
		for _, n := range []int{512, 4095, 4096, 32767, 32768, 32769, 65534, 65535, 65536, 155029} {
			pair(n)
		}
		for _, d := range []int{3, 5, 6, 7, 9, 15, 23, 31, 32, 63, 64, 100, 129, 223, 513, 1051, 2003, 4090, 4096, 5100, 8130, 12803, 16384, 30011, 32768, 32769} {
			include(bytes.Repeat(random(d), 3))
		}
		type frame struct {
			w, h int
			rgba []byte
		}
		submitImage := func(w, h int, pixels []byte) {
			header := be.AppendUint32(nil, uint32(w))
			header = be.AppendUint32(header, uint32(h))
			submit('P', append(header, pixels...))
		}
		var images []frame
		for _, dims := range [][2]int{{1, 1}, {2, 1}, {3, 2}, {60, 51}, {4096, 1}, {1, 4096}, {257, 251}, {1024, 1024}} {
			w, h := dims[0], dims[1]
			for _, pixels := range [][]byte{bytes.Repeat(random(4*w), h), bytes.Repeat([]byte{0x12, 0x34, 0x56, 0x78}, w*h), random(4 * w * h)} {
				images = append(images, frame{w, h, pixels})
				submitImage(w, h, pixels)
			}
		}
		var spellings []string
		for _, data := range streams {
			if len(data) <= 512 {
				word := base64.StdEncoding.EncodeToString(data)
				spellings = append(spellings, word)
				submit('B', []byte(word))
			}
		}
		invalid := []string{"^==+", "====", "AA ", "/w", "Zg=A", "Zg==AQ==", "A===", "AP==", "Zg== ", "v+x=", "abc"}
		for _, bad := range invalid {
			submit('B', []byte(bad))
		}
		badImages := []frame{{5, 5, []byte{0}}, {4097, 1, make([]byte, 4097*4)}, {2, 0, nil}, {1, 4097, make([]byte, 4097*4)}, {2048, 513, make([]byte, 2048*513*4)}}
		for _, bad := range badImages {
			submitImage(bad.w, bad.h, bad.rgba)
		}
		install := installed(t)
		src := filepath.Join(install.root, "library", "tests", "fixtures", "media", "encoding.hap")
		for index, mode := range bothModes {
			flags := append([]string{"--grant", "stdin", "--grant", "stdout"}, mode...)
			driver := install.build(t, src, fmt.Sprintf("encoding-%d", index), flags...)
			reply := command{stdin: request, dir: install.work, isolated: true}.execute(t, driver)
			out := reply.stdout
			take := func(valid bool) []byte {
				t.Helper()
				if len(out) < 4 {
					t.Fatalf("%v truncated result header", mode)
				}
				n := be.Uint32(out)
				out = out[4:]
				if valid == (n == ^uint32(0)) {
					t.Fatalf("%v unexpected result length %d, expected success = %v", mode, n, valid)
				}
				if !valid {
					return nil
				}
				if uint64(n) > uint64(len(out)) {
					t.Fatalf("%v truncated result body", mode)
				}
				payload := out[:n]
				out = out[n:]
				return payload
			}
			var types byte
			for i, original := range streams {
				encoded := take(true)
				if !bytes.Equal(inflateFrame(t, encoded, len(original)), original) {
					t.Fatalf("compressed stream %d differs", i)
				}
				types |= 1 << ((encoded[2] >> 1) & 3)
			}
			if types != 3 {
				t.Fatalf("expected both stored and fixed blocks, got mask %d", types)
			}
			for _, p := range images {
				verifyPNG(t, take(true), p.w, p.h, p.rgba)
			}
			for _, word := range spellings {
				if string(take(true)) != word {
					t.Fatalf("changed canonical Base64 %q", word)
				}
			}
			rejected := len(invalid) + len(badImages)
			for range rejected {
				take(false)
			}
			if len(out) != 0 {
				t.Fatalf("%v trailing %d bytes after last sample", mode, len(out))
			}
			t.Logf("%v verified %d streams, %d images, %d Base64 spellings and %d rejections", mode, len(streams), len(images), len(spellings), rejected)
		}
	})
	t.Run("site", func(t *testing.T) {
		page := installed(t).compiler(t, "run", "library/tests/fixtures/ui/pixels.hap", "--grant", "stdout")
		data := regexp.MustCompile(`data:image/png;base64,([^"]+)`).FindStringSubmatch(page)
		if len(data) != 2 {
			t.Fatal("missing PNG in page")
		}
		verifyPNG(t, imageData(t, []byte(data[1])), 2, 2, []byte{10, 40, 60, 255, 20, 80, 120, 0, 20, 80, 120, 0, 250, 30, 2, 128})
	})
}
