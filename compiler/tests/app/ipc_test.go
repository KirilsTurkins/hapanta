package app

import (
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Build the D-Bus wire representation independently, including alignment
// between variants and the final padding excluded by the header length.
func busMethod(order binary.ByteOrder, serial uint32, path, member, iface, destination string) []byte {
	data := make([]byte, 16)
	data[0], data[1], data[3] = 'l', 1, 1
	if order == binary.BigEndian {
		data[0] = 'B'
	}
	order.PutUint32(data[8:], serial)
	pad := func() {
		for len(data)%8 != 0 {
			data = append(data, 0)
		}
	}
	field := func(code, signature byte, text string) {
		pad()
		data = append(data, code, 1, signature, 0)
		data = append(data, 0, 0, 0, 0)
		order.PutUint32(data[len(data)-4:], uint32(len(text)))
		data = append(data, text...)
		data = append(data, 0)
	}
	field(1, 'o', path)
	if iface != "" {
		field(2, 's', iface)
	}
	field(3, 's', member)
	field(6, 's', destination)
	order.PutUint32(data[12:], uint32(len(data)-16))
	pad()
	return data
}

func TestIPCFrames(t *testing.T) {
	env := installed(t)
	var suite strings.Builder
	const cases = 32
	for i := range cases {
		serial := uint32(0xFFFFFFE0 + i)
		dest := "org.example.service" + strings.Repeat("x", i%8)
		name := "Get" + strings.Repeat("B", i)
		path := "/" + strings.Repeat("x", i*5)
		iface, extra := "", ""
		if i%2 == 1 {
			iface = "net.example.Interface"
			extra = fmt.Sprintf(", interface: b%q", iface)
		}
		if i%4 >= 2 {
			dest = fmt.Sprintf(":1.%d", i)
		}
		expected := busMethod(binary.LittleEndian, serial, path, name, iface, dest)
		big := busMethod(binary.BigEndian, serial, path, name, iface, dest)
		n := binary.BigEndian.Uint32(big[12:])
		fmt.Fprintf(&suite, `"Method header %d matches both byte orders" ⊨
    spec ← ⟨serial: %d, path: b%q, member: b%q, destination: b%q%s⟩
    ⟨bytes: expected⟩ ↞ std.bytes.Unhex "%x"
    ⟨bytes: big⟩ ↞ std.bytes.Unhex "%x"
    ⟨bytes: wire⟩ ↞ std.ipc.bus.Method spec
    wire ≡ expected
    ⟨message: msg⟩ ↞ std.ipc.bus.Parse big , b"rest"
    (¬ msg.little) ∧ msg.serial = spec.serial
    msg.fields ≡ big[16…%d]
    msg.rest ≡ b"rest"
    (std.ipc.bus.Parse ¯1 ↓ big) ≡ ⟨need: 1⟩
`, i, serial, path, name, dest, extra, expected, big, 16+n)
		if int(n)+16 != len(big) {
			suite.WriteString("    (std.ipc.bus.Parse (¯1 ↓ big) , [1u8]) ≡ ⟨invalid: ⟨⟩⟩\n")
		}
		framed := binary.BigEndian.AppendUint32(nil, uint32(len(big)))
		framed = append(framed, big...)
		fmt.Fprintf(&suite, `    ⟨bytes: local⟩ ↞ std.bytes.Unhex "%s"
    (std.ipc.local.Frame big).bytes ≡ local
    (std.ipc.local.Parse local , wire).frame ≡ ⟨bytes: big, rest: wire⟩

`, hex.EncodeToString(framed))
	}
	program := env.write(t, suite.String())
	for _, mode := range bothModes {
		env.test(t, program, cases, mode...)
	}
}
