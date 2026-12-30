package app

import (
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Use the bit-serial definition, independent of the reflected byte table
// shared by Hapanta's checksums. The RTU suffix is low byte first.
func controllerCRC(data []byte) uint16 {
	sum := uint16(0xffff)
	for _, b := range data {
		sum ^= uint16(b)
		for range 8 {
			low := sum & 1
			sum >>= 1
			if low != 0 {
				sum ^= 0xa001
			}
		}
	}
	return sum
}

func TestControllerWire(t *testing.T) {
	t.Run("ua", testControllerVariants)
	env := installed(t)
	var suite strings.Builder
	suite.WriteString("Hex s ← (std.bytes.Unhex s).bytes\n")
	counts := []int{1, 2, 3, 7, 8, 9, 15, 16, 17, 31, 32, 63, 64, 65, 123, 246, 247, 248, 255, 256, 257, 511, 1024, 1967, 1968}
	for _, n := range counts {
		packed := make([]byte, (n+7)/8)
		for j := range n {
			if (j*7+3)%11 < 5 {
				packed[j/8] |= byte(1 << (j % 8))
			}
		}
		request := binary.BigEndian.AppendUint16([]byte{15, 0, 9}, uint16(n))
		request = append(request, byte(len(packed)))
		request = append(request, packed...)
		wire := append([]byte{247}, request...)
		wire = binary.LittleEndian.AppendUint16(wire, controllerCRC(wire))
		reply := append([]byte{1, byte(len(packed))}, packed...)
		fmt.Fprintf(&suite, `
"Coils and RTU framing at count %d" ⊨
    flags ← 5 > 11 ∣ 3 + 7 × ⍳ %d
    ⟨pdu: pdu⟩ ↞ std.hardware.modbus.WriteCoils ⟨start: 9, values: flags⟩
    pdu ≡ Hex "%x"
    (pdu std.hardware.modbus.Reply 5 ↑ pdu) ≡ ⟨acknowledged: ⟨⟩⟩
    ⟨pdu: read⟩ ↞ std.hardware.modbus.ReadCoils ⟨start: 9, count: %d⟩
    (read std.hardware.modbus.Reply Hex "%x").bits ≡ flags
    wire ← Hex "%x"
    spec ← ⟨unit: 247, pdu: pdu⟩
    (std.hardware.modbus.Rtu spec).bytes ≡ wire
    (std.hardware.modbus.ParseRtu wire).frame ≡ spec
    (std.hardware.modbus.ParseRtu [246u8] , 1 ↓ wire) ≡ ⟨checksum: ⟨⟩⟩
`, n, n, request, n, reply, wire)
		if n%8 != 0 {
			request[len(request)-1] |= 128
			reply[len(reply)-1] |= 128
			fmt.Fprintf(&suite, `    (read std.hardware.modbus.Reply Hex "%x") ≡ ⟨invalid: ⟨⟩⟩
    ((Hex "%x") std.hardware.modbus.Reply 5 ↑ pdu) ≡ ⟨invalid: ⟨⟩⟩
`, reply, request)
		}
	}
	words := []int{1, 2, 7, 8, 31, 63, 97, 121, 122, 123, 124, 125}
	for _, n := range words {
		registers := []byte{3, byte(n * 2)}
		for j := range n {
			registers = binary.BigEndian.AppendUint16(registers, uint16(j*1573+511))
		}
		fmt.Fprintf(&suite, `
"Network register words at count %d" ⊨
    expected ← 65536 ∣ 511 + 1573 × ⍳ %d
    ⟨pdu: read⟩ ↞ std.hardware.modbus.ReadHolding ⟨start: 100, count: %d⟩
    reply ← Hex "%x"
    (read std.hardware.modbus.Reply reply).registers ≡ expected
    (read std.hardware.modbus.Reply ¯1 ↓ reply) ≡ ⟨invalid: ⟨⟩⟩
    result ← std.hardware.modbus.WriteRegisters ⟨start: 100, values: expected⟩
`, n, n, n, registers)
		if n > 123 {
			suite.WriteString("    result ≡ ⟨invalid: ⟨⟩⟩\n")
		} else {
			write := append(binary.BigEndian.AppendUint16([]byte{16, 0, 100}, uint16(n)), registers[1:]...)
			fmt.Fprintf(&suite, "    result.pdu ≡ Hex \"%x\"\n", write)
		}
	}
	program := env.write(t, suite.String())
	for _, mode := range bothModes {
		env.test(t, program, len(counts)+len(words), mode...)
	}
}

// Part 6 requires all nonzero input bytes to decode as true and exactly
// one on output. Exercise arrays and scalars, including a following frame.
func testControllerVariants(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    parsed ← "part" ⍙ std.hardware.opcua.ParseVariant raw , b"next"
    ¬ parsed.exists : "invalid"
    parsed.value.rest ≢ b"next" : "rest"
    std.bytes.Hex (std.hardware.opcua.Variant parsed.value.value).bytes
`
	var rows, want []string
	check := func(raw, canonical []byte) {
		rows = append(rows, hex.EncodeToString(raw))
		want = append(want, hex.EncodeToString(canonical))
	}
	truth := binary.LittleEndian.AppendUint32([]byte{0x81}, 256)
	normalized := binary.LittleEndian.AppendUint32([]byte{0x81}, 256)
	for n := range 256 {
		bit := byte(0)
		if n > 0 {
			bit = 1
		}
		check([]byte{1, byte(n)}, []byte{1, bit})
		truth = append(truth, byte(n))
		normalized = append(normalized, bit)
	}
	check(truth, normalized)
	for _, width := range []int{1, 2, 4, 8} {
		for _, n := range []int{0, 1, 7, 128, 513} {
			kind := map[int]byte{1: 2, 2: 4, 4: 6, 8: 8}[width]
			wire := binary.LittleEndian.AppendUint32([]byte{128 + kind}, uint32(n))
			for j := range n {
				word := binary.LittleEndian.AppendUint64(nil, uint64(j*701+3)*0x102040810204081)
				wire = append(wire, word[:width]...)
			}
			check(wire, wire)
			wire[0]++
			check(wire, wire)
		}
	}
	for _, n := range []int{0, 1, 7, 8, 127, 255, 511, 512, 513, 1024, 16384} {
		for _, tag := range []byte{0x8c, 0x8f} {
			wire := binary.LittleEndian.AppendUint32([]byte{tag}, uint32(n))
			for j := range n {
				if j%1024 < 512 {
					wire = binary.LittleEndian.AppendUint32(wire, 0xffffffff)
					continue
				}
				field := []byte("Hapanta")
				if j%11 == 0 {
					field = field[:j%7]
				}
				wire = binary.LittleEndian.AppendUint32(wire, uint32(len(field)))
				wire = append(wire, field...)
			}
			check(wire, wire)
		}
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d scalar and array UA Variants", len(rows))
}
