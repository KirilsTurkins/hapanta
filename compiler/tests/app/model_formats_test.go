package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"math"
	"strings"
	"testing"
)

// Use the same non-square float32 weights in three unrelated file layouts.
// Construct each input from the wire grammar. No reader under test has
// supplied the expected bytes, field numbers, dimensions or offsets.
func TestModelFormats(t *testing.T) {
	env := installed(t)
	le := binary.LittleEndian
	raw := le.AppendUint32(nil, math.Float32bits(3))
	raw = le.AppendUint32(raw, math.Float32bits(4))
	fixture := func(header string) []byte {
		return append(append(le.AppendUint64(nil, uint64(len(header))), header...), raw...)
	}
	safe := fixture(`{"W":{"shape":[2,1],"data_offsets":[0,8],"dtype":"F32"},"__metadata__":{"origin":"α"}}`)
	ggString := func(s string) []byte {
		return append(le.AppendUint64(nil, uint64(len(s))), s...)
	}
	gg := append([]byte("GGUF"), le.AppendUint32(nil, 3)...)
	gg = le.AppendUint64(gg, 1)
	gg = le.AppendUint64(gg, 1)
	gg = append(gg, ggString("general.architecture")...)
	gg = le.AppendUint32(gg, 8)
	gg = append(gg, ggString("linear")...)
	gg = append(gg, ggString("W")...)
	gg = le.AppendUint32(gg, 2)
	gg = le.AppendUint64(gg, 1) // GGUF fastest dimension first
	gg = le.AppendUint64(gg, 2)
	gg = le.AppendUint32(gg, 0)
	offset := len(gg)
	gg = le.AppendUint64(gg, 0)
	gg = append(gg, make([]byte, -len(gg)&31)...)
	start := len(gg)
	gg = append(gg, raw...)
	padded := append(bytes.Clone(gg), make([]byte, 24)...)
	change := func(data []byte, at int, value byte) []byte {
		out := bytes.Clone(data)
		out[at] = value
		return out
	}

	// Length-delimited protobuf records and unsigned fields for a
	// MatMul graph in ONNX IR 8 with the default domain at opset 13.
	join := func(parts ...[]byte) []byte { return bytes.Join(parts, nil) }
	number := protobufNumber
	blob := protobufBlob
	str := func(field uint64, s string) []byte { return blob(field, []byte(s)) }
	model := func(weight []byte, input string, defaults bool) []byte {
		optional := func(fields ...[]byte) []byte {
			if defaults {
				return join(fields...)
			}
			return nil
		}
		port := func(name string, width uint64) []byte {
			shape := join(blob(1, number(1, 1)), blob(1, number(1, width)))
			tensor := join(number(1, 1), blob(2, shape))
			return join(str(1, name), blob(2, blob(1, tensor)), optional(str(3, "")))
		}
		node := join(str(1, input), str(1, "W"), str(2, "y"), optional(str(3, "")), str(4, "MatMul"), optional(str(6, ""), str(7, "")))
		graph := join(blob(1, node), str(2, "dot"), blob(5, weight), optional(str(10, "")), blob(11, port("x", 2)), blob(12, port("y", 1)))
		opset := join(optional(str(1, "")), number(2, 13))
		return join(number(1, 8), optional(str(2, ""), str(3, ""), str(4, ""), number(5, 0), str(6, "")), blob(7, graph), blob(8, opset))
	}
	typed := join(blob(1, []byte{2, 1}), number(2, 1), str(8, "W"))
	named := join(number(1, 2), number(1, 1), number(2, 1), str(8, "W"))
	canonical := model(join(named, blob(9, raw), str(12, "")), "x", true)
	onnx := model(join(typed, blob(4, raw)), "x", false)
	mixed := model(join(typed, blob(4, raw[:4]), []byte{4<<3 | 5}, raw[4:]), "x", false)
	for i, flags := range bothModes {
		name := []string{"optimized", "reference"}[i]
		t.Run(name, func(t *testing.T) {
			exe := env.build(t, "library/tests/fixtures/formats/models.hap", "models"+name, append(flags, "--grant", "argv", "--grant", "stdout")...)
			invoke := func(kind string, data []byte, extra ...string) string {
				t.Helper()
				args := append([]string{kind, hex.EncodeToString(data)}, extra...)
				out, stderr := env.invoke(t, exe, "", 0, args...)
				if stderr != "" {
					t.Fatal(stderr)
				}
				return strings.TrimSpace(out)
			}
			read := func(kind string, data []byte) []byte {
				t.Helper()
				out := invoke(kind, data)
				result, err := hex.DecodeString(out)
				if err != nil {
					t.Fatalf("%s read failed for %d bytes: %q", kind, len(data), out)
				}
				return result
			}
			reject := func(kind string, data ...[]byte) {
				t.Helper()
				for j, b := range data {
					if got := invoke(kind, b); got != "rejected" {
						t.Fatalf("%s invalid input %d (%d bytes) returned %s", kind, j, len(b), got)
					}
				}
			}

			// Use the unpadded GGUF file and the ONNX file ending with
			// its required opset. No proper prefix is a complete model.
			for _, file := range []struct {
				kind string
				data []byte
			}{{"safe", safe}, {"gguf", gg}, {"onnx", onnx}} {
				if got := invoke(file.kind, file.data, "prefixes"); got != fmt.Sprint(len(file.data)) {
					t.Fatalf("%s accepted prefix %s of %d bytes", file.kind, got, len(file.data))
				}
			}

			got := read("safe", safe)
			if len(got) < 8 {
				t.Fatal("missing SafeTensors prefix")
			}
			n := le.Uint64(got)
			if n > uint64(len(got)-8) || n%8 != 0 || !bytes.Equal(got[8+n:], raw) {
				t.Fatalf("invalid SafeTensors layout %x", got)
			}
			var desc struct {
				Metadata map[string]string `json:"__metadata__"`
				W        struct {
					Dtype   string
					Shape   []int
					Offsets []int `json:"data_offsets"`
				}
			}
			if err := json.Unmarshal(got[8:8+n], &desc); err != nil {
				t.Fatal(err)
			}
			if desc.Metadata["origin"] != "α" || desc.W.Dtype != "F32" || fmt.Sprint(desc.W.Shape) != "[2 1]" || fmt.Sprint(desc.W.Offsets) != "[0 8]" {
				t.Fatalf("wrong SafeTensors descriptor %+v", desc)
			}
			reject("safe", safe[:7], safe[:len(safe)-1], change(safe, 7, 255),
				fixture(`{"W":{"shape":[2,1],"data_offsets":[0,8],"dtype":"F32"},"W":{"shape":[0],"data_offsets":[8,8],"dtype":"F32"}}`),
				fixture(`{"W":{"shape":[2147483647,2147483647,2147483647],"data_offsets":[0,8],"dtype":"F32"}}`))

			for _, data := range [][]byte{gg, padded} {
				if got := read("gguf", data); !bytes.Equal(got, padded) {
					t.Fatalf("wrong GGUF directory or alignment %x", got)
				}
			}
			reject("gguf", gg[:23], gg[:len(gg)-1], change(gg, offset, 1), change(gg, start-1, 1), change(gg, 8, 2), change(gg, 31, 255))

			for j, data := range [][]byte{onnx, mixed, canonical} {
				if got := read("onnx", data); !bytes.Equal(got, canonical) {
					t.Fatalf("wrong ONNX canonical fields for input %d\n got %x\nwant %x", j, got, canonical)
				}
			}
			reject("onnx", onnx[:len(onnx)-1], model(join(typed, blob(4, raw[:7])), "x", false),
				model(join(number(1, 0), number(2, 1), str(8, "W"), blob(4, raw)), "x", false),
				model(join(named, blob(9, raw)), "undefined", false),
				model(join(named, number(14, 1)), "x", false),
				model(join(typed, blob(4, raw), blob(9, raw)), "x", false),
				join(onnx, number(1, 8)))
		})
	}
}
