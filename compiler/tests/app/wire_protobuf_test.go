package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"strings"
)

// These are the only wire kinds used by this test's schema and the
// ONNX graph fixture. Generate the descriptors independently of Hapanta.
func protobufNumber(field, n uint64) []byte {
	return binary.AppendUvarint(binary.AppendUvarint(nil, field<<3), n)
}
func protobufBlob(field uint64, payload []byte) []byte {
	prefix := binary.AppendUvarint(nil, field<<3|2)
	return append(binary.AppendUvarint(prefix, uint64(len(payload))), payload...)
}

func protobufWireCases(out *strings.Builder) int {
	join := func(fields ...[]byte) []byte { return bytes.Join(fields, nil) }
	num, blob := protobufNumber, protobufBlob
	str := func(id uint64, s string) []byte { return blob(id, []byte(s)) }
	field := func(name string, id, kind, label uint64, extra ...[]byte) []byte {
		return blob(2, join(str(1, name), num(3, id), num(4, label), num(5, kind), join(extra...)))
	}
	file := func(path string, record []byte, extra ...[]byte) []byte {
		return blob(1, join(str(1, path), str(2, "sample"), blob(4, record), str(12, "proto3"), join(extra...)))
	}
	child := file("data.proto", join(str(1, "Data"), field("id", 1, 5, 1), field("name", 2, 9, 1)))
	entry := join(str(1, "ItemsEntry"), field("key", 1, 9, 1), field("value", 2, 11, 1, str(6, ".sample.Data")), blob(7, num(7, 1)))
	build := func(target string, group uint64) []byte {
		parent := join(str(1, "Event"), field("items", 1, 11, 3, str(6, target)), field("ids", 2, 17, 3),
			field("first", 3, 9, 1, num(9, group)), field("second", 4, 9, 1, num(9, group)),
			field("status", 5, 14, 1, str(6, ".sample.Event.Status")),
			blob(3, entry), blob(4, join(str(1, "Status"), blob(2, join(str(1, "UNKNOWN"), num(2, 0))))),
			blob(8, str(1, "choice")))
		return file("event.proto", parent, str(3, "data.proto"))
	}
	parent := build(".sample.Event.ItemsEntry", 0)
	set := join(parent, child)
	key := str(1, "k")
	id := num(1, 42)
	name := str(2, "λ")
	fields := join(blob(1, join(key, blob(2, id), blob(2, name))), num(2, 3), blob(2, []byte{2, 4}), str(3, "old"), num(300, 7), str(4, "last"), num(5, 12))
	want := join(blob(1, join(key, blob(2, join(id, name)))), blob(2, []byte{3, 2, 4}), str(4, "last"), num(5, 12))
	fmt.Fprintf(out, `"Read a FileDescriptorSet, merge map fragments and pack repeated fields" ⊨
    set ← (std.bytes.Unhex "%x").bytes
    ⟨schema: schema⟩ ↞ "sample.Event" std.formats.protobuf.Descriptor set
    2 = ≢ schema.messages
    "sample.Event.Status" ≡ (⊃ schema.enums[0]).name
    data ← (std.bytes.Unhex "%x").bytes
    expected ← (std.bytes.Unhex "%x").bytes
    ⟨fields: fields⟩ ↞ schema std.formats.protobuf.Decode data
    6 = ≢ fields
    "k" ≡ (⊃ fields[0]).value.key
    (⊃ fields[4]).value ≡ "last"
    ⟨bytes: expected⟩ ≡ std.formats.protobuf.Encode ⟨schema: schema, fields: fields⟩
    ⟨fields: fields⟩ ≡ schema std.formats.protobuf.Decode expected
    ⟨invalid: ⟨⟩⟩ ≡ schema std.formats.protobuf.Decode ¯1 ↓ data
`, set, fields, want)
	invalid := [][]byte{
		parent, join(parent, child, child), join(build(".sample.Other", 0), child),
		join(build(".sample.Event.ItemsEntry", 1), child), set[:len(set)-1], join(set, []byte{10, 128}),
		file("empty.proto", join(str(1, "Event"), field("bad", 19000, 9, 1))),
		file("group.proto", join(str(1, "Event"), field("group", 2, 10, 1))),
		file("bad.proto", join(str(1, "Event"), field("wrong", 1, 9, 3, blob(8, num(2, 1))))),
	}
	for i, raw := range invalid {
		fmt.Fprintf(out, `"Reject inconsistent binary descriptor %d" ⊨
    set ← (std.bytes.Unhex "%x").bytes
    ⟨invalid: ⟨⟩⟩ ≡ "sample.Event" std.formats.protobuf.Descriptor set
`, i, raw)
	}
	return 1 + len(invalid)
}
