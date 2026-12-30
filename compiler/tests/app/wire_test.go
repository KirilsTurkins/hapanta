package app

import (
	"encoding/base32"
	"encoding/base64"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"math/big"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
	"time"
	"unicode/utf16"
)

// Go supplies independent wire examples. The compiled application must
// read through the real file capability, parse every line and re-encode
// it with the requested normalization and padding.
func TestWireInputs(t *testing.T) {
	rng := rand.New(rand.NewSource(127046))
	root := t.TempDir()
	writeInstants(t, rng, root)
	writeEncodings(t, rng, root)
	app := source(t, `
CheckTime ⟨state: n, item: line⟩ ←
    p ← " " std.text.Split line.text
    ⟨parsed: t⟩ ↞ std.time.ParseInstant p[0]
    ⟨number: expected⟩ ↞ ℤ std.math.number.Parse p[1]
    expected ≠ t.unixNanoseconds : ⟨stop: ⟨wrongNanos: line.number⟩⟩
    ⟨formatted: s⟩ ↞ std.time.FormatInstant t
    s ≢ p[2] : ⟨stop: ⟨wrongStamp: line.number⟩⟩
    ⟨continue: n + 1⟩

CheckBytes ⟨state: n, item: line⟩ ←
    p ← "," std.text.Split line.text
    ⟨bytes: data⟩ ↞ std.bytes.Unhex p[0]
    ⟨bytes: decoded⟩ ↞ std.bytes.Unbase64 p[1]
    data ≢ decoded : ⟨stop: ⟨decoded: line.number⟩⟩
    p[0] ≢ std.bytes.Hex decoded : ⟨stop: ⟨hex: line.number⟩⟩
    p[1] ≢ std.bytes.Base64 data : ⟨stop: ⟨base64: line.number⟩⟩
    p[2] ≢ std.bytes.HexUpper data : ⟨stop: ⟨hexUpper: line.number⟩⟩
    p[3] ≢ std.bytes.Base64Url data : ⟨stop: ⟨base64Url: line.number⟩⟩
    ⟨bytes: data⟩ ≢ std.bytes.Unbase64Url p[3] : ⟨stop: ⟨url: line.number⟩⟩
    p[4] ≢ std.encoding.base32.Encode data : ⟨stop: ⟨base32: line.number⟩⟩
    p[5] ≢ std.encoding.base32.EncodeHex data : ⟨stop: ⟨base32Hex: line.number⟩⟩
    ⟨bytes: data⟩ ≢ std.encoding.base32.Decode p[4] : ⟨stop: ⟨unbase32: line.number⟩⟩
    ⟨bytes: data⟩ ≢ std.encoding.base32.DecodeHex p[5] : ⟨stop: ⟨unbase32Hex: line.number⟩⟩
    ⟨continue: n + 1⟩

⎕ Times input ← ⎕ input std.task.stream.FoldUntil ⟨initial: 0, step: CheckTime⟩
⎕ Bytes input ← ⎕ input std.task.stream.FoldUntil ⟨initial: 0, step: CheckBytes⟩

⎕ Main env ⇐
    dates ← ⎕ env.files std.io.WithLines ⟨path: "instants", run: Times⟩
    printed ← ⎕ std.io.console.Print dates
    dates ≢ ⟨finished: 4096⟩ : 2
    checks ← ⎕ env.files std.io.WithLines ⟨path: "bytes", run: Bytes⟩
    log ← ⎕ std.io.console.Print checks
    checks ≢ ⟨finished: 269⟩ : 3
    0
`)
	for _, opts := range [][]string{nil, {"--no-opt"}} {
		args := []string{"run", app, "--grant", "files=read:" + root}
		checkLines(t, run(t, append(args, opts...)...), []string{"⟨finished: 4096⟩", "⟨finished: 269⟩"})
	}
}

func writeEncodings(t *testing.T, rng *rand.Rand, dir string) {
	var lengths []int
	for i := 0; i <= 256; i++ {
		lengths = append(lengths, i)
	}
	lengths = append(lengths, 511, 512, 513, 1023, 1024, 1025, 2047, 2048, 2049, 4096, 8191, 16384)
	var lines strings.Builder
	for _, length := range lengths {
		data := make([]byte, length)
		for i := range data {
			data[i] = byte(rng.Uint32())
		}
		fmt.Fprintf(&lines, "%s,%s,%X,%s,%s,%s\n", hex.EncodeToString(data),
			base64.StdEncoding.EncodeToString(data), data, base64.RawURLEncoding.EncodeToString(data),
			base32.StdEncoding.EncodeToString(data), base32.HexEncoding.EncodeToString(data))
	}
	save(t, filepath.Join(dir, "bytes"), lines.String())
}

func writeInstants(t *testing.T, rng *rand.Rand, dir string) {
	var dates []time.Time
	years := []int{1, 4, 50, 100, 400, 900, 1492, 1582, 1600, 1699, 1700, 1752, 1800, 1899, 1900, 1901, 1969, 1970, 1999, 2000, 2001, 2099, 2100, 2300, 2400, 9999}
	for _, year := range years {
		for m := time.January; m <= time.December; m++ {
			first := time.Date(year, m, 1, 0, 0, 0, 0, time.UTC)
			dates = append(dates, first, first.AddDate(0, 1, -1))
		}
	}
	min := time.Date(1, 1, 1, 0, 0, 0, 0, time.UTC).Unix()
	max := time.Date(10000, 1, 1, 0, 0, 0, 0, time.UTC).Unix()
	for len(dates) < 4096 {
		sec := min + rng.Int63n(max-min)
		dates = append(dates, time.Unix(sec, 0).UTC())
	}
	var lines strings.Builder
	for _, instant := range dates {
		offset := rng.Intn(2879) - 1439
		if instant.Year() == 1 || instant.Year() == 9999 {
			offset = 0
		}
		local := instant.In(time.FixedZone("", offset*60))
		zone := local.Format("-07:00")
		if offset == 0 && rng.Intn(2) == 0 {
			zone = "Z"
		}
		digits := rng.Intn(10)
		unit := 1
		for i := digits; i < 9; i++ {
			unit *= 10
		}
		nanos := rng.Intn(1000000000/unit) * unit
		fraction := ""
		if digits != 0 {
			fraction = fmt.Sprintf(".%09d", nanos)[:digits+1]
		}
		text := local.Format("2006-01-02T15:04:05") + fraction + zone
		utc := instant.Add(time.Duration(nanos)).Format(time.RFC3339Nano)
		// UnixNano overflows well inside the wire protocol's year range.
		value := new(big.Int).Mul(big.NewInt(instant.Unix()), big.NewInt(1000000000))
		value.Add(value, big.NewInt(int64(nanos)))
		fmt.Fprintf(&lines, "%s %s %s\n", text, value.String(), utc)
	}
	save(t, filepath.Join(dir, "instants"), lines.String())
}

// Expected bytes come from the integer encoding rules, independent of
// the library reader and writer. Exercise both sides of each length cut.
func TestWireBoundaries(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	n := 0
	for _, length := range []int{1, 15, 16, 255, 256, 65535, 65536} {
		var head []byte
		switch {
		case length < 16:
			head = []byte{0x90 | byte(length)}
		case length < 65536:
			head = binary.BigEndian.AppendUint16([]byte{0xdc}, uint16(length))
		default:
			head = binary.BigEndian.AppendUint32([]byte{0xdd}, uint32(length))
		}
		fmt.Fprintf(&cases, `"MessagePack array of %d fixints" ⊨
    values ← [%d] ▽ [⊂ ¯1]
    expected ← (std.bytes.Unhex "%x").bytes , [%d] ▽ [255u8]
    ⟨bytes: expected⟩ ≡ std.formats.msgpack.Encode values
    ⟨value: values⟩ ≡ std.formats.msgpack.Decode expected
    ⟨invalid: ⟨⟩⟩ ≡ std.formats.msgpack.Decode ¯1 ↓ expected
`, length, length, head, length)
		n++
	}
	for i, value := range []int64{0, -1, 63, -64, 64, -65, 1<<31 - 1, -1 << 31, 1<<63 - 1, -1 << 63} {
		encoded := binary.AppendVarint(nil, value)
		fmt.Fprintf(&cases, `"ZigZag field %d" ⊨
    v ← %s
    raw ← (std.bytes.Unhex "%x").bytes
    field ← ⟨number: 1, type: "sint64", value: v⟩
    data ← [8u8] , raw
    ⟨bytes: data⟩ ≡ std.formats.protobuf.Encode [⊂ field]
    ⟨fields: [⊂ field]⟩ ≡ [⟨number: 1, type: "sint64"⟩] std.formats.protobuf.Decode data
    ⟨bytes: raw⟩ ≡ ["long"] std.formats.avro.Encode [⊂ v]
    ⟨fields: [⊂ v]⟩ ≡ ["long"] std.formats.avro.Decode raw
`, i, strings.ReplaceAll(fmt.Sprint(value), "-", "¯"), encoded)
		n++
	}
	n += tomlWireCases(&cases)
	n += protobufWireCases(&cases)
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, n, mode...)
	}
}

// Enumerate all permitted splits of an occurrence range independently
// of the prefix maxima used by the CDDL matcher.
func TestWireCompositions(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	cases.WriteString(`"CDDL occurrence ranges for every sign pattern of length zero through seven" ⊨
    ⟨schema: schema⟩ ↞ std.cbor.cddl.Parse "v = [1*3 int, ? uint, 1*2 nint, * uint]"
    Accept bytes ← schema std.cbor.cddl.Validate (std.cbor.Parse (std.bytes.Unhex bytes).bytes).parsed
`)
	for n := 0; n <= 7; n++ {
		var words, valid []string
		for mask := 0; mask < 1<<n; mask++ {
			raw := []byte{0x80 + byte(n)}
			for i := 0; i < n; i++ {
				raw = append(raw, byte(mask>>i&1)<<5)
			}
			ok := false
			for prefix := 1; prefix <= 3; prefix++ {
				for optional := 0; optional <= 1; optional++ {
					start := prefix + optional
					for length := 1; length <= 2 && start+length <= n; length++ {
						// Only the run of negative integers may have set bits
						// after the initial unconstrained signed integers.
						if mask>>prefix == ((1<<length)-1)<<optional {
							ok = true
						}
					}
				}
			}
			words = append(words, fmt.Sprintf("%q", hex.EncodeToString(raw)))
			valid = append(valid, fmt.Sprint(ok))
		}
		fmt.Fprintf(&cases, "    [%s] ≡ Accept¨ [%s]\n", strings.Join(valid, " ⋄ "), strings.Join(words, " ⋄ "))
	}
	rng := rand.New(rand.NewSource(1404))
	points := []rune{'A', '雪', 0xd7ff, 0xe000, 0xffff, 0x10000, 0x10ffff}
	for len(points) < 320 {
		v := rune(32 + rng.Intn(0x110000-32))
		if v < 0xd800 || v > 0xdfff {
			points = append(points, v)
		}
	}
	var big, little []byte
	for _, unit := range utf16.Encode(points) {
		big = binary.BigEndian.AppendUint16(big, unit)
		little = binary.LittleEndian.AppendUint16(little, unit)
	}
	fmt.Fprintf(&cases, `"UTF-16 endian conversions and RTF signed surrogate controls" ⊨
    word ← (std.text.FromUtf8 (std.bytes.Unhex "%x").bytes).decoded
    be ← (std.bytes.Unhex "%x").bytes
    le ← (std.bytes.Unhex "%x").bytes
    be ≡ std.text.utf16.EncodeBig word
    le ≡ std.text.utf16.EncodeLittle word
    ⟨decoded: word⟩ ≡ std.text.utf16.DecodeLittle le
    ⟨decoded: word⟩ ≡ std.text.utf16.DecodeBig be
    ⟨paragraphs: [word]⟩ ≡ std.formats.rtf.Decode (std.formats.rtf.Encode [word]).bytes
`, []byte(string(points)), big, little)
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, 2, mode...)
	}
}

// Build both TZif blocks independently, then ask Go for the offset just
// before and exactly at each transition. Include times outside signed i32.
func TestTimeTransitions(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	block := func(width int, times []int64) []byte {
		out := append([]byte("TZif3"), make([]byte, 15)...)
		for _, n := range []int{0, 0, 0, len(times), 2, 8} {
			out = binary.BigEndian.AppendUint32(out, uint32(n))
		}
		for _, s := range times {
			if width == 4 {
				out = binary.BigEndian.AppendUint32(out, uint32(s))
			} else {
				out = binary.BigEndian.AppendUint64(out, uint64(s))
			}
		}
		for i := range times {
			out = append(out, byte(1-i%2))
		}
		for i, s := range []int32{-12600, 20700} {
			out = binary.BigEndian.AppendUint32(out, uint32(s))
			out = append(out, byte(i), byte(4*i))
		}
		return append(out, []byte("WST\x00EST\x00")...)
	}
	small := []int64{-1 << 31, -1, 0, 1, 1<<31 - 1}
	wide := append(append([]int64{-5000000000}, small...), 5000000000)
	raw := append(block(4, small), block(8, wide)...)
	raw = append(raw, '\n', '\n')
	loc, err := time.LoadLocationFromTZData("fixture", raw)
	if err != nil {
		t.Fatal(err)
	}
	fmt.Fprintf(&cases, `"TZif 32-bit and 64-bit instants agree with independent timezone lookup" ⊨
    raw ← (std.bytes.Unhex "%x").bytes
    ⟨zone: zone⟩ ↞ std.time.tzif.Decode raw
    std.dev.test.Require ⟨bytes: raw⟩ std.dev.expect.Equal (std.time.tzif.Encode zone)
    ⟨rules: rules⟩ ↞ ⟨name: "fixture", version: "3"⟩ std.time.tzif.Rules zone
    Offset ns ← (⟨unixNanoseconds: ns⟩ std.calendar.InZone rules).zoned.offset
    (std.time.tzif.Decode 1 ↓ raw) ≡ ⟨invalid: ⟨⟩⟩
    narrower ← {⍵ + 4294967296}⌾_.legacy.at zone
    (std.time.tzif.Encode narrower) ≡ ⟨invalid: ⟨⟩⟩
    overflow ← {⍵ + 256}⌾_.table.index zone
    (std.time.tzif.Encode overflow) ≡ ⟨invalid: ⟨⟩⟩
`, raw)
	var points, offsets []string
	for _, s := range wide {
		for _, dt := range []int64{-1, 0, 1} {
			sample := time.Unix(s, dt)
			_, offset := sample.In(loc).Zone()
			points = append(points, fmt.Sprint(sample.UnixNano()))
			offsets = append(offsets, fmt.Sprint(offset))
		}
	}
	vector := func(xs []string) string { return strings.ReplaceAll(strings.Join(xs, "‿"), "-", "¯") }
	fmt.Fprintf(&cases, "    %s ≡ Offset¨ %s\n", vector(offsets), vector(points))
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, 1, mode...)
	}
}

// TestNamedZones derives European transitions from the last Sunday in
// the month. Probe both sides in nanoseconds, including 400-year wraps
// beyond the range of Go's UnixNano.
func TestNamedZones(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	const name = "Europe/Berlin"
	for _, year := range []int{2000, 2024, 2099, 2100, 2199, 2399, 2400, 2499, 2500, 2900, 9700, 9999} {
		fmt.Fprintf(&cases, `"Berlin transition instants in %d" ⊨
    name ← "%s"
    Zone n ← (⟨unixNanoseconds: n⟩ std.calendar.InZone name).zoned
`, year, name)
		for i, month := range []time.Month{time.March, time.October} {
			last := time.Date(year, month+1, 0, 1, 0, 0, 0, time.UTC)
			sunday := last.AddDate(0, 0, -int(last.Weekday()))
			sec := sunday.Unix()
			a, b := 3600, 7200
			if i == 1 {
				a, b = b, a
			}
			fmt.Fprintf(&cases, `    t%d ← 1000000000 × %d
    (Zone t%d - 1).offset ≡ %d
    (Zone t%d).offset ≡ %d
    (Zone t%d + 1).offset ≡ %d
`, i, sec, i, a, i, b, i, b)
			fmt.Fprintf(&cases, `    c%d ← ⟨date: ⟨year: %d, month: %d, day: %d⟩, hour: 2, minute: 30, second: 0, nanosecond: 1⟩
`, i, year, month, sunday.Day())
		}
		cases.WriteString(`    ⟨gap: missing⟩ ↞ c0 std.calendar.Resolve name
    missing.zone ≡ name
    ⟨ambiguous: options⟩ ↞ c1 std.calendar.Resolve name
    options.unixNanoseconds ≡ 1 + t1 + ¯1800000000000‿1800000000000
    ∧/ {c1 ≡ (Zone ⍵).local}¨ options.unixNanoseconds

`)
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, 12, mode...)
	}
}
