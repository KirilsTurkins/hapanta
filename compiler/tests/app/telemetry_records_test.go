package app

import (
	"encoding/hex"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Use separate per-flow running totals. Combining flows first would give
// the wrong remainder on bins that overlap a fractional share.
func TestIPFIXIntervals(t *testing.T) {
	const source = `methods ← "proportional"‿"uniform"‿"start"‿"end"‿"mid"
Evaluate line ←
    numbers ← (ℤ[·] std.formats.json.Decode std.text.Utf8 line).decoded
    spec ← ⟨interval: numbers[0], method: methods[numbers[1]]⟩
    Row i ← ⟨key: numbers[i], start: numbers[i + 1], end: numbers[i + 2], packets: numbers[i + 3], octets: numbers[i + 4]⟩
    flows ← Row¨ 2 + 5 × ⍳ ⌊ (≢ numbers) ÷ 5
    totals ← (spec std.net.ipfix.Aggregate flows).flows
    Print bin ← "," std.text.Join std.text.Show¨ [bin.key ⋄ bin.start ⋄ bin.end ⋄ bin.packets ⋄ bin.octets ⋄ bin.present ⋄ bin.initiated ⋄ bin.completed]
    "/" std.text.Join Print¨ totals
`
	rng := rand.New(rand.NewSource(7015))
	var lines, want []string
	for sample := range 160 {
		width, method := 1+rng.Intn(32), sample%5
		numbers := []int{width, method}
		var bins [][2]int
		totals := map[[2]int]*[5]int{}
		for range 1 + rng.Intn(7) {
			key, start := rng.Intn(3), rng.Intn(52)
			stop := start + rng.Intn(23)
			packets, octets := rng.Intn(37), rng.Intn(10000)
			numbers = append(numbers, key, start, stop, packets, octets)
			end := max(start+1, stop)
			first, last := start/width, (end-1)/width
			target := []int{-1, -1, first, last, (start + (end-start)/2) / width}[method]
			consumed, oldPackets, oldOctets := 0, 0, 0
			for b := first; b <= last; b++ {
				k := [2]int{key, b}
				if totals[k] == nil {
					totals[k] = new([5]int)
					bins = append(bins, k)
				}
				r := totals[k]
				r[2]++
				if b == first {
					r[3]++
				}
				if b == last {
					r[4]++
				}
				if method >= 2 {
					if b == target {
						r[0] += packets
						r[1] += octets
					}
					continue
				}
				length, total := min(end, (b+1)*width)-max(start, b*width), end-start
				if method == 1 {
					length = 1
					total = last - first + 1
				}
				consumed += length
				nextPackets, nextOctets := packets*consumed/total, octets*consumed/total
				r[0] += nextPackets - oldPackets
				r[1] += nextOctets - oldOctets
				oldPackets, oldOctets = nextPackets, nextOctets
			}
		}
		var result []string
		for _, k := range bins {
			row := totals[k]
			result = append(result, fmt.Sprintf("%d,%d,%d,%d,%d,%d,%d,%d", k[0], width*k[1], width*(k[1]+1), row[0], row[1], row[2], row[3], row[4]))
		}
		lines = append(lines, workflowJSON(t, numbers))
		want = append(want, strings.Join(result, "/"))
	}
	checkLineApplication(t, source, lines, want)
	t.Logf("verified %d interval projections in five allocation modes", len(lines))
}

func TestSyslogParameters(t *testing.T) {
	const source = `Evaluate line ←
    input ← (std.bytes.Unhex line).bytes
    value ← (std.text.FromUtf8 input).decoded
    element ← ⟨id: "a", params: [⟨name: "k", value: value⟩]⟩
    message ← ⟨facility: 23, severity: 7, timestamp: "-", host: "db", app: "log", process: "-", id: "-", elements: [⊂ element], present: true, utf8: false, body: [255u8]⟩
    wire ← (std.net.syslog.Write message).bytes
    frame ← (std.net.syslog.Frame wire).bytes
    result ← (std.net.syslog.Unframe frame , b"next").frame
    (result.message ≢ message) ∨ result.rest ≢ b"next" : "mismatch"
    std.bytes.Hex wire
`
	escape := strings.NewReplacer(`\`, `\\`, `]`, `\]`, `"`, `\"`)
	rng := rand.New(rand.NewSource(5424))
	alphabet := []rune("😀éa界 \t\\]\n\"")
	var lines, want []string
	check := func(s string) {
		lines = append(lines, hex.EncodeToString([]byte(s)))
		data := `<191>1 - db log - - [a k="` + escape.Replace(s) + `"] ` + "\xff"
		want = append(want, hex.EncodeToString([]byte(data)))
	}
	for _, n := range []int{0, 1, 61, 62, 63, 64, 65, 126, 127, 128, 255, 256, 257, 511, 512, 1023, 2048} {
		check(strings.Repeat("x", n) + `\"`)
		check(strings.Repeat(`\`, n))
		var word strings.Builder
		for range n {
			word.WriteRune(alphabet[rng.Intn(len(alphabet))])
		}
		check(word.String())
	}
	checkLineApplication(t, source, lines, want)
	t.Logf("verified %d syslog parameters and length-delimited frames", len(lines))
}
