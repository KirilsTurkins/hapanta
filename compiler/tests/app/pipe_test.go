package app

import (
	"fmt"
	"path/filepath"
	"strconv"
	"testing"
)

// A failure in an earlier checked expression takes priority over an
// earlier array position in a subsequent expression or reduction.
func TestPipelineOrder(t *testing.T) {
	source := filepath.Join("..", "regression", "pipe_order.hap")
	plan := run(t, "explain", source, "--ir")
	for _, kind := range []string{"map", "scan", "sum"} {
		requireText(t, plan, "hp_chain_"+kind+"_i32")
	}

	type fault struct {
		mode        string
		input       []byte
		index, line int
	}
	var cases []fault
	add := func(mode string, values []int, index, line int) {
		data := make([]byte, 0, len(values)*4)
		for _, n := range values {
			data = strconv.AppendInt(data, int64(n), 10)
			data = append(data, ' ')
		}
		data[len(data)-1] = '\n'
		cases = append(cases, fault{mode, data, index, line})
	}
	fill := func(n, v int) []int {
		values := make([]int, n)
		for i := range values {
			values[i] = v
		}
		return values
	}
	const maximum = 2147483647
	const middle = (1 << 30) - 2
	for _, k := range []int{0, 15, 16, 63, 64, 255, 256, 4094, 4095, 4096, 4097, 8191, 8192, 16397} {
		values := append(fill(k, -1073741825), middle+1, maximum, maximum)
		add("map", values, k+1, 2)
		if k == 0 || k == 4096 || k == 16397 {
			add("map", values[:k+1], k, 3)
			add("map", append(fill(k, -1), -1073741825), k, 4)
		}
	}
	for i, mode := range []string{"sum", "scan"} {
		line := 9 + 5*i
		for _, k := range []int{1, 4095, 4096, 4097, 8192, 9397} {
			cancel := append(append([]int{middle}, fill(k-1, -1)...), 0, -2)
			add(mode, cancel, k, line)
			if k == 1 || k == 4096 || k == 8192 {
				late := append(append(cancel, fill(4096, -1)...), middle+1)
				add(mode, late, k+4098, line-1)
				add(mode, append(late, maximum), k+4099, line-2)
			}
		}
	}
	for _, k := range []int{0, 15, 16, 63, 255, 4095, 4096, 8191, 16397} {
		add("absolute", append(append([]int{maximum}, fill(k, 0)...), -maximum-1), k+1, 17)
		add("absolute", append(fill(k, 0), maximum), k, 18)
	}
	for _, k := range []int{0, 15, 16, 255, 511, 512, 1023, 2049, 4096} {
		selected := append(append(fill(511, 0), fill(k, 1)...), fill(29, 0)...)
		selected = append(selected, maximum-k, 0, 1)
		add("selected", selected, k+1, 22)
		add("interval", selected, k+1, 25)
	}
	if len(cases) != 80 {
		t.Fatalf("expected 80 test vectors, got %d", len(cases))
	}
	root := t.TempDir()
	answers := make([]string, len(cases))
	for i, mode := range [][]string{{"--no-opt"}, nil, {"--max256"}, {"--sse2"}, {"--scalar"}} {
		exe := filepath.Join(root, executableName(fmt.Sprintf("checked %d", i)))
		run(t, append([]string{"build", source, "-o", exe}, mode...)...)
		for j, c := range cases {
			out := command{exit: 1, stdin: c.input}.execute(t, exe, c.mode)
			err := string(out.stderr)
			if len(out.stdout) != 0 {
				t.Fatalf("mode %v test %d left stdout %q", mode, j, out.stdout)
			}
			requireText(t, err, fmt.Sprintf("pipe_order.hap:%d:", c.line), fmt.Sprintf("overflow at index %d", c.index))
			if i == 0 {
				answers[j] = err
			} else if err != answers[j] {
				t.Fatalf("case %d %v\n%s\nwant %s", j, mode, err, answers[j])
			}
		}
		t.Logf("%v matched %d ordered failures and exact diagnostics", mode, len(cases))
	}
}
