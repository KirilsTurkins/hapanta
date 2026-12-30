package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"image"
	"image/color"
	"image/png"
	"math"
	"strings"
	"testing"
)

// Read emitted files independently of the corresponding Hapanta readers.
func TestImageProcessing(t *testing.T) {
	env := installed(t)
	guide := guideListings(t, env.libraryGuide("media/pixels.md"))
	input := env.write(t, pixelReaderCases(t)+"\n"+strings.Join(guide, "\n\n"))
	for index, flags := range bothModes {
		name := []string{"optimized", "reference"}[index]
		t.Run(name, func(t *testing.T) {
			env.test(t, input, 5, flags...)
			exe := env.build(t, "library/tests/fixtures/media/pixels.hap", "pixels"+name, append(flags, "--grant", "stdout")...)
			out, stderr := env.invoke(t, exe, "", 0)
			lines := strings.Fields(out)
			if stderr != "" || len(lines) != 6 {
				t.Fatalf("expected six files, got %d (%s)", len(lines), stderr)
			}
			readFile := func(n int, length int) []byte {
				t.Helper()
				data, err := hex.DecodeString(lines[n])
				if err != nil || len(data) < length {
					t.Fatalf("file %d, %d bytes, %v", n, len(data), err)
				}
				return data
			}
			le := binary.LittleEndian
			ico := readFile(0, 22)
			if le.Uint16(ico[2:]) != 1 || le.Uint16(ico[4:]) != 1 || ico[6] != 2 || ico[7] != 1 || le.Uint32(ico[18:]) != 22 || int(le.Uint32(ico[14:])) != len(ico)-22 {
				t.Fatal("bad icon directory")
			}
			im, err := png.Decode(bytes.NewReader(ico[22:]))
			if err != nil {
				t.Fatal(err)
			}
			if im.Bounds().Dx() != 2 || im.Bounds().Dy() != 1 || color.NRGBAModel.Convert(im.At(1, 0)) != (color.NRGBA{B: 255, A: 255}) {
				t.Fatal("wrong icon pixels")
			}
			rgba := []byte{255, 0, 0, 255, 0, 0, 255, 255}
			dds := readFile(1, 136)
			if string(dds[:4]) != "DDS " || le.Uint32(dds[20:]) != 8 || le.Uint32(dds[92:]) != 255 || !bytes.Equal(dds[128:], rgba) {
				t.Fatal("incorrect DDS pitch, red mask or data")
			}
			ktx := readFile(2, 76)
			if le.Uint32(ktx[28:]) != 0x8058 || le.Uint32(ktx[64:]) != 8 || !bytes.Equal(ktx[68:], rgba) {
				t.Fatal("incorrect GL_RGBA8 level")
			}
			modern := readFile(3, 196)
			start := le.Uint64(modern[80:])
			if le.Uint32(modern[12:]) != 37 || le.Uint32(modern[104:]) != 92 || le.Uint16(modern[114:]) != 88 || le.Uint64(modern[88:]) != 8 || start > uint64(len(modern)) || !bytes.Equal(modern[start:], rgba) {
				t.Fatal("incorrect KTX2 level index or descriptor")
			}
			fits := readFile(4, 5760)
			if string(fits[:10]) != "SIMPLE  = " || string(fits[480:483]) != "END" || !bytes.Equal(fits[2880:2886], []byte{255, 0, 0, 0, 0, 255}) || !bytes.Equal(fits[2886:], make([]byte, 2874)) {
				t.Fatal("incorrect planar FITS HDU")
			}
			exr := readFile(5, 379)
			if le.Uint32(exr) != 20000630 || le.Uint64(exr[331:]) != 339 || le.Uint32(exr[339:]) != 0 || le.Uint32(exr[343:]) != 32 {
				t.Fatal("incorrect OpenEXR scanline table")
			}
			for k, want := range []float32{1, 1, 0, 2, 0, 0, 1, 0} {
				if got := math.Float32frombits(le.Uint32(exr[347+4*k:])); got != want {
					t.Fatalf("ABGR plane sample %d = %g, want %g", k, got, want)
				}
			}
		})
	}
}

// Start with independently encoded pixels and a rectangular image so that
// transposition, channel order and clockwise direction are all observable.
func pixelReaderCases(t *testing.T) string {
	t.Helper()
	const w, h = 9, 5
	src := image.NewNRGBA(image.Rect(0, 0, w, h))
	rotated := image.NewNRGBA(image.Rect(0, 0, h, w))
	var bitmap, expanded bytes.Buffer
	fmt.Fprintf(&bitmap, "P4\n%d %d\n", w, h)
	for y := 0; y < h; y++ {
		var row [2]byte
		for x := 0; x < w; x++ {
			pixel := color.NRGBA{R: byte(x * 23), G: byte(y * 47), B: byte(x + y), A: byte(255 - x*y)}
			src.SetNRGBA(x, y, pixel)
			rotated.SetNRGBA(h-1-y, x, pixel)
			v := byte(255)
			if (x+y)%3 == 0 {
				row[x/8] |= 128 >> (x % 8)
				v = 0
			}
			expanded.Write([]byte{v, v, v, 255})
		}
		row[1] |= 0x7f // Padding bits do not belong to the next row.
		bitmap.Write(row[:])
	}
	var stream bytes.Buffer
	if err := png.Encode(&stream, src); err != nil {
		t.Fatal(err)
	}
	return fmt.Sprintf(`Bytes word ← (std.bytes.Unhex word).bytes

"Rotate an independent PNG through the named representation" ⊨
    ⟨image: original⟩ ↞ std.media.png.Decode Bytes "%x"
    pixels ← (std.image.Pixels original).pixels
    ⟨image: restored⟩ ↞ std.image.FromPixels pixels
    turned ← (restored std.image.transform.Rotate 90).image
    turned.rgba ≡ Bytes "%x"
    original ≡ (turned std.image.transform.Rotate 270).image

"Nine-bit rows ignore padding and respect the exact decoded extent" ⊨
    wire ← Bytes "%x"
    ⟨limit: ⟨⟩⟩ ≡ 44 std.media.pbm.DecodeWithin wire
    ⟨image: decoded⟩ ↞ 45 std.media.pbm.DecodeWithin wire
    decoded.rgba ≡ Bytes "%x"
    ⟨invalid: ⟨⟩⟩ ≡ std.media.pbm.Decode ¯1 ↓ wire
`, stream.Bytes(), rotated.Pix, bitmap.Bytes(), expanded.Bytes())
}
