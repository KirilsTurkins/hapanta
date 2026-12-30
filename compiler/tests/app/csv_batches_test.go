package app

import (
	"encoding/csv"
	"encoding/hex"
	"fmt"
	"io"
	"strings"
	"testing"
)

// Vary every byte boundary without changing the record sequence, error,
// or absolute row offsets. Empty blocks are valid even inside a scalar.
func testCSVBatches(t *testing.T) {
	const runner = `part ← ⟨name: text, n: u8⟩
Rows batch ←
    Record i ←
        hex ← std.bytes.Hex std.text.Utf8 batch.records[i].name
        (std.text.Show batch.positions[i]) , ":" , hex , ":" , (std.text.Show batch.records[i].n) , ";"
    0 = ≢ batch.records : ""
    "" std.text.Join Record¨ ⍳ ≢ batch.records
Status batch ←
    ("invalid" ⍙ batch).exists : "invalid:" , (std.text.Show batch.invalid.row) , ":" , std.text.Show batch.invalid.position
    ("malformed" ⍙ batch).exists : "malformed:" , std.text.Show batch.malformed
    ("badHeader" ⍙ batch).exists : "header"
    ("limit" ⍙ batch).exists : "limit:" , std.text.Show batch.limit.position
    "done"
Evaluate line ←
    chunks ← "," std.text.Split line
    Read state ←
        Pull _ ←
            state.i = ≢ chunks : std.formats.csv.Finish state.parser
            state.parser std.formats.csv.Feed (std.bytes.Unhex chunks[state.i]).bytes
        batch ← Pull ⟨⟩
        output ← state.output , Rows batch
        ¬ ("state" ⍙ batch).exists : output , Status batch
        Read ⟨i: state.i + 1, parser: batch.state, output: output⟩
    initial ← part std.formats.csv.StartRecords ⟨limits: ⟨rows: 5, record: 128, bytes: 512⟩⟩
    Read ⟨i: 0, parser: initial, output: ""⟩
`
	var lines, expected []string
	parts := func(raw, want string) {
		payload := hex.EncodeToString([]byte(raw))
		for i := 0; i <= len(payload); i += 2 {
			lines = append(lines, payload[:i]+",,"+payload[i:])
			expected = append(expected, want)
		}
		var bytes []string
		for i := 0; i < len(payload); i += 2 {
			bytes = append(bytes, payload[i:i+2])
		}
		lines = append(lines, strings.Join(bytes, ","))
		expected = append(expected, want)
	}
	// InputOffset is the first byte of the next row, including CRLF
	// and quoted newlines in the preceding record.
	confirmed := func(raw string) string {
		r := csv.NewReader(strings.NewReader(raw))
		if _, err := r.Read(); err != nil {
			t.Fatal(err)
		}
		var out strings.Builder
		for {
			start := r.InputOffset()
			row, err := r.Read()
			if err == io.EOF {
				break
			}
			if err != nil {
				t.Fatal(err)
			}
			fmt.Fprintf(&out, "%d:%x:%s;", start, row[0], row[1])
		}
		return out.String()
	}
	const header = "name,n\r\n"
	const prefix = header + "\"雪,🪐\",1\r\n\"x\"\"y\nz\",255\n"
	const four = prefix + ",0\nλ,13\n"
	for _, raw := range []string{header, prefix, four, strings.TrimSuffix(four, "\n")} {
		parts(raw, confirmed(raw)+"done")
	}
	parts("", "header")
	parts("name,name\nignored,2\n", "header")
	parts(prefix+"private,999", confirmed(prefix)+fmt.Sprintf("invalid:2:%d", len(prefix)))
	parts(prefix+"private,999\nX,\"x\"!\n", confirmed(prefix)+fmt.Sprintf("invalid:2:%d", len(prefix)))
	parts(prefix+"broken\"", confirmed(prefix)+fmt.Sprintf("malformed:%d", len(prefix)+6))
	parts(prefix+"\"incomplete", confirmed(prefix)+fmt.Sprintf("malformed:%d", len(prefix+"\"incomplete")))
	parts(four+"x,1\n", confirmed(four)+fmt.Sprintf("limit:%d", len(four)+3))
	checkLineApplication(t, runner, lines, expected)
	t.Logf("%d typed CSV chunk layouts", len(lines))
}
