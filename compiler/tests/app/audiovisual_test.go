package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// Write the container fixtures independently of the library's chunk readers.
func movieBox(tag string, parts ...[]byte) []byte {
	body := bytes.Join(parts, nil)
	return append(append(binary.BigEndian.AppendUint32(nil, uint32(len(body)+8)), tag...), body...)
}
func aviChunk(tag string, parts ...[]byte) []byte {
	body := bytes.Join(parts, nil)
	chunk := append([]byte(tag), binary.LittleEndian.AppendUint32(nil, uint32(len(body)))...)
	chunk = append(chunk, body...)
	if len(body)%2 != 0 {
		chunk = append(chunk, 0)
	}
	return chunk
}

func TestAudiovisual(t *testing.T) {
	t.Run("shader", checkShader)
	t.Run("canvas", checkCanvas)
	t.Run("media boundaries", checkMediaBoundaries)
	testVideoExtensions(t)
	t.Run("vorbis", func(t *testing.T) {
		env := installed(t)
		for _, mode := range bothModes {
			flags := append([]string{"--force", "--grant", "stdout"}, mode...)
			exe := env.build(t, "library/tests/fixtures/media/vorbis.hap", "vorbis", flags...)
			out, _ := env.invoke(t, exe, "", 0)
			if strings.TrimSpace(out) == "unavailable" {
				t.Skip("Windows Vorbis decoder unavailable")
			}
			if strings.TrimSpace(out) != "silence" {
				t.Fatal(out)
			}
		}
	})
	t.Run("guide", func(t *testing.T) {
		env := installed(t)
		parts := guideListings(t, env.libraryGuide("media/audiovisual.md"))
		for _, mode := range bothModes {
			env.test(t, env.write(t, strings.Join(parts, "\n\n")), 5, mode...)
		}
	})
	t.Run("keyframe", func(t *testing.T) {
		env := installed(t)
		src := fmt.Sprintf(`"One AVC IDR picture in a self-contained movie" ⊨
    data ← (std.bytes.Unhex "%x").bytes
    (std.media.movie.Parse data).info.duration = 1
    ⟨frames: frames⟩ ↞ 4096 std.media.video.DecodeWithin data
    1 = ≢ frames
    image ← (⊃ frames[0]).image
    image.width = 64
    image.height = 64
    image.rgba[3] = 255u8
    ⟨limit: ⟨⟩⟩ ≡ 4095 std.media.video.DecodeWithin data
`, avcMovie())
		for _, mode := range bothModes {
			env.test(t, env.write(t, src), 1, mode...)
		}
	})
	t.Run("containers", func(t *testing.T) {
		env := installed(t)
		mvhd := make([]byte, 100)
		binary.BigEndian.PutUint32(mvhd[12:], 1000)
		binary.BigEndian.PutUint32(mvhd[16:], 3000)
		handler := make([]byte, 24)
		copy(handler[8:], "vide")
		movie := movieBox("moov", movieBox("mvhd", mvhd), movieBox("trak", movieBox("mdia", movieBox("hdlr", handler))))
		mp4 := append(movieBox("ftyp", []byte("isom0000")), movie...)
		avih := make([]byte, 56)
		for off, v := range map[int]uint32{0: 40000, 16: 1, 24: 1, 32: 16, 36: 16} {
			binary.LittleEndian.PutUint32(avih[off:], v)
		}
		strh := make([]byte, 56)
		copy(strh, "vidsDIB ")
		for off, v := range map[int]uint32{20: 1, 24: 25, 32: 1} {
			binary.LittleEndian.PutUint32(strh[off:], v)
		}
		strf := make([]byte, 40)
		for off, v := range map[int]uint32{0: 40, 4: 16, 8: 16, 12: 24<<16 | 1, 20: 768} {
			binary.LittleEndian.PutUint32(strf[off:], v)
		}
		stream := aviChunk("LIST", []byte("strl"), aviChunk("strh", strh), aviChunk("strf", strf))
		hdr := aviChunk("LIST", []byte("hdrl"), aviChunk("avih", avih), stream)
		block := aviChunk("00db", bytes.Repeat([]byte{25, 75, 125}, 256))
		avi := aviChunk("RIFF", []byte("AVI "), hdr, aviChunk("LIST", []byte("movi"), block))
		src := fmt.Sprintf(`Bytes s ← (std.bytes.Unhex s).bytes
"MP4 and unbranded QuickTime share movie timing" ⊨
    mp4 ← Bytes "%x"
    info ← (std.media.movie.Parse mp4).info
    info.duration = 3000
    info.scale = 1000
    (⊃ info.handlers[0]) ≡ b"vide"
    (std.media.movie.Parse (Bytes "%x")).info.brand ≡ b"qt  "
    ⟨invalid: ⟨⟩⟩ ≡ std.media.movie.Parse ¯1 ↓ mp4
"AVI contains one BGR frame" ⊨
    data ← Bytes "%x"
    info ← (std.media.avi.Parse data).info
    info.width = 16
    info.frames = 1
    768 = ≢ (⊃ info.packets[0]).bytes
    ⟨invalid: ⟨⟩⟩ ≡ std.media.avi.Parse ¯1 ↓ data
    decoded ← 256 std.media.video.DecodeWithin data
    (⊃ decoded.frames[0]).image.width = 16
    (4 ↑ (⊃ decoded.frames[0]).image.rgba) ≡ 125u8‿75u8‿25u8‿255u8
    ⟨limit: ⟨⟩⟩ ≡ 255 std.media.video.DecodeWithin data
"Windows PCM source reader respects its byte budget" ⊨
    sound ← ⟨rate: 44100, channels: 1, bits: 16, pcm: (([0u8])[0 × ⍳ 8192])⟩
    data ← (std.media.wav.Encode sound).bytes
    sound ≡ (8192 std.media.audio.DecodeWithin data).audio
    ⟨limit: ⟨⟩⟩ ≡ 8191 std.media.audio.DecodeWithin data
"MPEG-1 layer III silence with zero-length granules" ⊨
    frame ← (Bytes "fffb9064") , ([0u8])[0 × ⍳ 413]
    track ← frame[417 ∣ ⍳ 417 × 16]
    ⟨audio: sound⟩ ↞ 100000 std.media.audio.DecodeWithin track
    sound.rate = 44100
    sound.channels = 2
    (≢ sound.pcm) ≥ 4608
"AAC LC mono silence with no spectral bands" ⊨
    frame ← Bytes "fff15040017ffc00c80007"
    track ← frame[11 ∣ ⍳ 11 × 32]
    ⟨audio: sound⟩ ↞ 131072 std.media.audio.DecodeWithin track
    sound.rate = 44100
    sound.channels = 1
    65536 = ≢ sound.pcm
`, mp4, movie, avi)
		for _, mode := range bothModes {
			env.test(t, env.write(t, src), 5, mode...)
		}
	})
	t.Run("device scope", func(t *testing.T) {
		env := installed(t)
		for _, mode := range bothModes {
			options := append([]string{"--force", "--grant", "microphone", "--grant", "speakers", "--grant", "screen", "--grant", "camera"}, mode...)
			app := env.build(t, "library/tests/fixtures/media/peripherals.hap", "peripherals", options...)
			env.success(t, app, "", "")
		}
	})
	t.Run("installed face", func(t *testing.T) {
		env := installed(t)
		arial := filepath.Join(os.Getenv("SystemRoot"), "Fonts", "arial.ttf")
		if _, err := os.Stat(arial); os.IsNotExist(err) {
			t.Skip("Arial is absent")
		}
		for _, mode := range bothModes {
			options := append([]string{"--force", "--grant", "system", "--resource", "original=" + arial}, mode...)
			app := env.build(t, "library/tests/fixtures/media/installed.hap", "installed", options...)
			env.success(t, app, "", "")
		}
	})
	t.Run("private face", func(t *testing.T) {
		env := installed(t)
		dir := t.TempDir()
		data, err := os.ReadFile(filepath.Join(os.Getenv("SystemRoot"), "Fonts", "arial.ttf"))
		if os.IsNotExist(err) {
			t.Skip("Arial is absent")
		}
		if err != nil {
			t.Fatal(err)
		}
		if err = os.WriteFile(filepath.Join(dir, "face.ttf"), data, 0600); err != nil {
			t.Fatal(err)
		}
		for _, mode := range bothModes {
			options := append([]string{"--force", "--grant", "files=read:" + dir}, mode...)
			app := env.build(t, "library/tests/fixtures/media/typeface.hap", "typeface", options...)
			env.success(t, app, "", "")
		}
	})
}

// The platform may deliver the final RGB stride with sample zero. Check the
// decoded pixels, including the first sample, for each optional transform.
func testVideoExtensions(t *testing.T) {
	for _, tc := range []struct {
		name, tag, box, config, sample string
		size                           uint32
		pixel                          string
	}{
		// First IDR and parameter sets from a locally generated solid blue WinRT clip.
		{"HEVC", "hvc1", "hvcC", "0101400000009000000000003ff000fcfdf8f81e000b03a00001001740010c01ffff01400000030090000003000003003fac09a10001002842010101400000030090000003000003003fa0102020596b790964b8c04040000003004000000782a2000100074401c0f7c0cc90",
			"00000003460110000000272601af067896c679bff43e1febffb9afffffec53297ff0bfd97f3fef7b6e9884ac779a58008d80", 128, "(p[0] < 4u8) ∧ (p[1] < 4u8) ∧ p[2] > 250u8"},
		// Same 1x1 white AOMedia sync sample as cases/media/images.hap.
		{"AV1", "av01", "av1C", "81200000", "12000a073800061010d069320a1ff03fffffc40000af70", 1,
			"∧/ p > 250u8"},
		// Profile 0 lossless gray keyframe. Zero probability updates, DC prediction,
		// one 64x64 block, no residual. The tile decoder consumes zero bits throughout.
		{"VP9", "vp09", "vpcC", "01000000000a820606060000", "834983422003f003f00000000008" + strings.Repeat("00", 34), 64,
			"∧/ (p ≥ 126u8) ∧ p ≤ 133u8"},
	} {
		t.Run(tc.name, func(t *testing.T) {
			decode := func(s string) []byte {
				data, err := hex.DecodeString(s)
				if err != nil {
					t.Fatal(err)
				}
				return data
			}
			env := installed(t)
			movie := singlePicture(tc.tag, tc.size, movieBox(tc.box, decode(tc.config)), decode(tc.sample))
			src := env.write(t, fmt.Sprintf(`⎕ Main _ ⇐
    data ← (std.bytes.Unhex "%x").bytes
    result ← 16384 std.media.video.DecodeWithin data
    ("unavailable" ⍙ result).exists : ⎕ std.io.console.Print "unavailable"
    ⟨frames: frames⟩ ↞ result
    (≢ frames) ≠ 1 : 2
    image ← (⊃ frames[0]).image
    size ← %d
    ¬ ((image.width = image.height) ∧ (image.width = size) ∨ (size = 1) ∧ image.width = 2) : 3
    p ← 3 ↑ image.rgba
    ¬ (%s) : 4
    _ ← ⎕ std.io.console.Print "decoded"
    0
`, movie, tc.size, tc.pixel))
			for _, mode := range bothModes {
				flags := append([]string{"--force", "--grant", "stdout"}, mode...)
				exe := env.build(t, src, "picture", flags...)
				out, _ := env.invoke(t, exe, "", 0)
				if strings.TrimSpace(out) == "unavailable" {
					t.Skip("Windows decoder unavailable")
				}
				if strings.TrimSpace(out) != "decoded" {
					t.Fatal(out)
				}
			}
		})
	}
}

// Construct a 64 by 64 Baseline IDR from sixteen raw I_PCM macroblocks.
// No encoder installation, recordings or checked-in binary fixtures.
func avcMovie() []byte {
	bits := func(s string) []byte {
		s = strings.ReplaceAll(s, " ", "")
		s += strings.Repeat("0", (8-len(s)%8)%8)
		var out []byte
		for len(s) > 0 {
			v, err := strconv.ParseUint(s[:8], 2, 8)
			if err != nil {
				panic(err)
			}
			out = append(out, byte(v))
			s = s[8:]
		}
		return out
	}
	// Four-bit frame numbers, picture order type 2, one reference picture.
	sps := append([]byte{0x67, 66, 0xc0, 10}, bits("1 1 011 010 0 00100 00100 1 1 0 0 1")...)
	pps := append([]byte{0x68}, bits("1 1 0 0 1 1 1 0 00 1 1 1 0 0 0 1")...)
	slice := bits("01100101 1 011 1 0000 1 00 1 000011010")
	for i := 0; i < 16; i++ {
		if i > 0 {
			slice = append(slice, bits("000011010")...)
		}
		slice = append(slice, bytes.Repeat([]byte{byte(40 + 8*i)}, 256)...)
		slice = append(slice, bytes.Repeat([]byte{128}, 128)...)
	}
	slice = append(slice, 128)
	sample := append(binary.BigEndian.AppendUint32(nil, uint32(len(slice))), slice...)
	config := movieBox("avcC", []byte{1, 66, 0xc0, 10, 255, 225, 0, byte(len(sps))}, sps, []byte{1, 0, byte(len(pps))}, pps)
	return singlePicture("avc1", 64, config, sample)
}

func singlePicture(tag string, size uint32, config, sample []byte) []byte {
	words := func(v ...uint32) []byte {
		var b []byte
		for _, n := range v {
			b = binary.BigEndian.AppendUint32(b, n)
		}
		return b
	}

	box := movieBox
	ftyp := box("ftyp", []byte("isom"), words(0), []byte("isom"+tag))
	desc := make([]byte, 78)
	desc[7] = 1
	for off, v := range map[int]uint32{24: size<<16 | size, 28: 72 << 16, 32: 72 << 16, 40: 1 << 16, 74: 24<<16 | 65535} {
		binary.BigEndian.PutUint32(desc[off:], v)
	}
	stbl := box("stbl", box("stsd", words(0, 1), box(tag, desc, config)),
		box("stts", words(0, 1, 1, 1)), box("stsc", words(0, 1, 1, 1, 1)),
		box("stsz", words(0, uint32(len(sample)), 1)), box("stco", words(0, 1, uint32(len(ftyp)+8))))
	dinf := box("dinf", box("dref", words(0, 1), box("url ", words(1))))
	minf := box("minf", box("vmhd", words(1, 0, 0)), dinf, stbl)
	media := box("mdia", box("mdhd", words(0, 0, 0, 25, 1, 0x55c40000)), box("hdlr", words(0, 0), []byte("vide"), words(0, 0, 0), []byte{0}), minf)
	matrix := words(65536, 0, 0, 0, 65536, 0, 0, 0, 1<<30)
	track := box("trak", box("tkhd", words(7, 0, 0, 1, 0, 1, 0, 0, 0, 0), matrix, words(size<<16, size<<16)), media)
	header := box("mvhd", words(0, 0, 0, 25, 1, 65536, 1<<24, 0, 0), matrix, words(0, 0, 0, 0, 0, 0, 2))
	return bytes.Join([][]byte{ftyp, box("mdat", sample), box("moov", header, track)}, nil)
}

// Construct source bytes independently of Hapanta. Compare exact layouts
// before checking round trips so a matching pair of bugs cannot cancel.
func checkMediaBoundaries(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	cases.WriteString("Hex textValue ← (std.bytes.Unhex textValue).bytes\n")
	count := 0
	for _, pixels := range []int{1, 2, 61, 62, 63, 124, 125} {
		var runs []byte
		for remaining := pixels; remaining > 0; remaining -= 62 {
			runs = append(runs, 0xc0+byte(min(remaining, 62)-1))
		}
		fmt.Fprintf(&cases, `
"QOI run length %d" ⊨
    rgba ← (0u8‿0u8‿0u8‿255u8)[4 ∣ ⍳ %d]
    image ← ⟨width: %d, height: 1, rgba: rgba⟩
    data ← (std.media.qoi.Encode image).bytes
    (Hex "%x") ≡ ¯8 ↓ 14 ↓ data
    image ≡ (std.media.qoi.Decode data).image
`, pixels, pixels*4, pixels, runs)
		count++
	}
	for _, width := range []int{1, 2, 3, 4, 17} {
		stride := (3*width + 3) &^ 3
		wire := make([]byte, 54+2*stride)
		copy(wire, "BM")
		put := binary.LittleEndian.PutUint32
		put(wire[2:], uint32(len(wire)))
		put(wire[10:], 54)
		put(wire[14:], 40)
		put(wire[18:], uint32(width))
		put(wire[22:], 2)
		wire[26], wire[28] = 1, 24
		var expected []byte
		for y := 0; y < 2; y++ {
			for x := 0; x < width; x++ {
				r, g, b := byte(10+x), byte(30+y), byte(200-x)
				copy(wire[54+(1-y)*stride+3*x:], []byte{b, g, r})
				expected = append(expected, r, g, b, 255)
			}
		}
		fmt.Fprintf(&cases, `
"Bottom-up BGR width %d" ⊨
    wire ← Hex "%x"
    (Hex "%x") ≡ (std.media.bmp.Decode wire).image.rgba
    ("invalid" ⍙ std.media.bmp.Decode ¯1 ↓ wire).exists
`, width, wire, expected)
		count++
	}
	for _, n := range []int{1, 182, 183, 184} {
		payload := bytes.Repeat([]byte{0x71}, n)
		wire := []byte{0x47, 0x41, 0x23, 0x1f}
		if n < 184 {
			wire[3] = 0x3f
			wire = append(wire, byte(183-n))
			if n < 183 {
				wire = append(wire, 0)
				wire = append(wire, bytes.Repeat([]byte{255}, 182-n)...)
			}
		}
		fmt.Fprintf(&cases, `
"Transport adaptation length for %d payload bytes" ⊨
    data ← Hex "%x"
    spec ← ⟨pid: 291, start: true, counter: 15⟩
    wire ← Hex "%x"
    wire ≡ (spec std.media.mpegts.Encode data).bytes
    data ≡ (std.media.mpegts.Packet wire).packet.payload
`, n, payload, append(wire, payload...))
		count++
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, count, mode...)
	}
}
