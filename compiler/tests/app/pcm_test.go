package app

import (
	"encoding/binary"
	"encoding/hex"
	"math/rand"
	"testing"
)

// Use signed integer quotients and remainders for every rounding decision.
// This keeps the oracle independent of vector conversion and interpolation.
func TestPCMArithmetic(t *testing.T) {
	const runner = `spec ← ⟨samples: text, channels: ℤ, input: ℤ, output: ℤ, peak: ℤ, delay: ℤ, gain: ℤ⟩
Evaluate line ←
    p ← (spec std.formats.json.Decode std.text.Utf8 line).decoded
    s ← ⟨rate: p.input, bits: 16, channels: p.channels, pcm: (std.bytes.Unhex p.samples).bytes⟩
    mixed ← (s std.media.audio.Mix s).audio.pcm
    normalized ← (p.peak std.media.audio.Normalize s).audio.pcm
    delayed ← (⟨frames: p.delay, gain: p.gain⟩ std.media.audio.Echo s).audio.pcm
    changed ← (p.output std.media.audio.Resample s).audio.pcm
    "pcm-" , std.bytes.Hex mixed , normalized , delayed , changed
`
	var inputs, want []string
	round := func(n, d int) int {
		q, r := n/d, n%d
		if 2*r >= d {
			return q + 1
		}
		if -2*r > d {
			return q - 1
		}
		return q
	}
	rng := rand.New(rand.NewSource(910))
	for i := range 96 {
		in := []int{1, 2, 44100, 48000, 767999, 768000, 3, 7}[i%8]
		rate := []int{2, 5, 48000, 44100, 768000, 767999, 1, 6}[i%8]
		channels := []int{1, 2, 3, 5, 8, 32}[i/8%6]
		frames := rng.Intn(32) + 3
		if i%17 == 0 {
			frames = 0
		}
		if i%19 == 0 {
			frames = 1
		}
		delay := 1 + rng.Intn(5)
		gain := []int{-32768, -16384, 16384, 0, 32768, 7199, -1}[i%7]
		peak := []int{0, 1, 32767, 16384, 12345}[i%5]
		samples := make([]int, frames*channels)
		var src, out []byte
		write := func(v int) { out = binary.LittleEndian.AppendUint16(out, uint16(min(32767, max(-32768, v)))) }
		top := 0
		for j := range samples {
			x := rng.Intn(65536) - 32768
			if j < 6 {
				x = []int{-32768, 32767, -1, 2, 0, 1}[j]
			}
			if i%13 == 0 {
				x = 0
			}
			samples[j] = x
			src = binary.LittleEndian.AppendUint16(src, uint16(x))
			top = max(top, x, -x)
			write(x + x)
		}
		for _, x := range samples {
			write(round(x*peak, max(1, top)))
		}
		for j, x := range samples {
			if j >= channels*delay {
				x += round(gain*samples[j-channels*delay], 32768)
			}
			write(x)
		}
		for tick := 0; tick < frames*rate; tick += in {
			lo, hi := tick/rate, min(frames-1, tick/rate+1)
			for c := range channels {
				a, b := samples[channels*lo+c], samples[channels*hi+c]
				r := tick % rate
				write(round(a*(rate-r)+b*r, rate))
			}
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"samples": hex.EncodeToString(src), "channels": channels, "input": in, "output": rate, "peak": peak, "delay": delay, "gain": gain}))
		want = append(want, "pcm-"+hex.EncodeToString(out))
	}
	checkLineApplication(t, runner, inputs, want)
}

// Force boundaries inside 255-byte runs, at exact multiples and on empty
// packets. RFC 3533 uses a non-reflected CRC without a final complement.
func TestOggPages(t *testing.T) {
	const runner = `Evaluate line ←
    src ← (std.bytes.Unhex line).bytes
    pages ← (std.media.ogg.Decode src).pages
    again ← (std.media.ogg.Encode pages).bytes
    src ≢ again : "re-encode mismatch"
    packets ← (std.media.ogg.Packets pages).packets
    Join boxed ← (std.bytes.Hex ⊃ boxed) , "."
    "" std.text.Join Join¨ packets
`
	var inputs, want []string
	rng := rand.New(rand.NewSource(3533))
	for i := range 18 {
		var wire, body, lace []byte
		var packets string
		for j := range 11 {
			n := []int{0, 1, 254, 255, 256, 510, 511, 1020, rng.Intn(301)}[(i+j)%9]
			p := make([]byte, n)
			rng.Read(p)
			packets += hex.EncodeToString(p) + "."
			body = append(body, p...)
			for ; n >= 255; n -= 255 {
				lace = append(lace, 255)
			}
			lace = append(lace, byte(n))
		}
		continued := false
		for seq := 0; len(lace) > 0; seq++ {
			k := min(1+i%9, len(lace))
			l := lace[:k]
			lace = lace[k:]
			flags := byte(0)
			if seq == 0 {
				flags |= 2
			}
			if len(lace) == 0 {
				flags |= 4
			}
			if continued {
				flags |= 1
			}
			continued = l[k-1] == 255
			n := 0
			pos := ^uint64(0)
			for _, width := range l {
				n += int(width)
				if width < 255 {
					pos = uint64(seq)
				}
			}
			p := append([]byte("OggS"), 0, flags)
			p = binary.LittleEndian.AppendUint64(p, pos)
			p = binary.LittleEndian.AppendUint32(p, 0xfedcba97)
			p = binary.LittleEndian.AppendUint32(p, uint32(seq))
			p = binary.LittleEndian.AppendUint32(p, 0)
			p = append(p, byte(k))
			p = append(p, l...)
			p = append(p, body[:n]...)
			body = body[n:]
			var crc uint32
			for _, b := range p {
				crc ^= uint32(b) << 24
				for range 8 {
					if crc>>31 != 0 {
						crc = crc<<1 ^ 0x04c11db7
					} else {
						crc <<= 1
					}
				}
			}
			binary.LittleEndian.PutUint32(p[22:26], crc)
			wire = append(wire, p...)
		}
		inputs = append(inputs, hex.EncodeToString(wire))
		want = append(want, packets)
	}
	checkLineApplication(t, runner, inputs, want)
}
