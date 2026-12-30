package app

import (
	"fmt"
	"strings"
	"testing"
)

// Check the Hapanta evaluator against independent per-channel byte arithmetic.
func checkShader(t *testing.T) {
	const w, h = 17, 9
	data := make([]byte, 4*w*h)
	for i := range data {
		data[i] = byte(i*113 + i/13)
	}
	uniform := []int{240, 80, 128, 0}
	programs := []struct {
		source string
		value  func(int, int, int) int
	}{
		{"@poster", func(x, y, l int) int {
			v := int(data[4*(w*y+x)+[]int{1, 2, 0, 3}[l]])
			return v & []int{248, 252, 248, 255}[l]
		}},
		{"bgra u0 xor", func(x, y, l int) int {
			v := int(data[4*(w*y+x)+[]int{2, 1, 0, 3}[l]])
			return v ^ uniform[l]
		}},
		{"bgra #f3fc0000 and u0 xor #030420ff or", func(x, y, l int) int {
			v := int(data[4*(w*y+x)+[]int{2, 1, 0, 3}[l]])
			return v&[]int{243, 252, 0, 0}[l] ^ uniform[l] | []int{3, 4, 32, 255}[l]
		}},
		{"dup bgra xor", func(x, y, l int) int {
			p := data[4*(w*y+x):]
			return int(p[l] ^ p[[]int{2, 1, 0, 3}[l]])
		}},
		{"arbg invert gbar u0 and", func(x, y, l int) int {
			// arbg -> [~a, ~r, ~b, g] -> [~r, ~b, g, ~a]
			v := int(data[4*(w*y+x)+[]int{0, 2, 1, 3}[l]])
			if l != 2 {
				v = 255 - v
			}
			return v & uniform[l]
		}},
		{"u0 mul #10203000 add", func(x, y, l int) int {
			v := int(data[4*(w*y+x)+l])
			return min(255, (127+uniform[l]*v)/255+[]int{16, 32, 48, 0}[l])
		}},
		{"drop uv invert sample bgra", func(x, y, l int) int {
			return int(data[4*((h-1-y)*w+w-1-x)+[]int{2, 1, 0, 3}[l]])
		}},
		{"drop west east avg north south avg absdiff", func(x, y, l int) int {
			v := func(x, y int) int { return int(data[4*(w*y+x)+l]) }
			a := (v(max(0, x-1), y) + v(min(w-1, x+1), y) + 1) / 2
			b := (v(x, max(0, y-1)) + v(x, min(h-1, y+1)) + 1) / 2
			return max(a, b) - min(a, b)
		}},
		{"dup luma u0 mix", func(x, y, l int) int {
			p := data[4*(w*y+x):]
			a, b := int(p[l]), (54*int(p[0])+183*int(p[1])+19*int(p[2])+128)/256
			if l == 3 {
				return a
			}
			return (a*(255-uniform[l]) + b*uniform[l] + 127) / 255
		}},
		{"u0 div input swap sub", func(x, y, l int) int {
			v := int(data[4*(w*y+x)+l])
			if uniform[l] == 0 {
				return v
			}
			return max(0, v-min(255, (255*v+uniform[l]/2)/uniform[l]))
		}},
		{"dup invert input #80706050 lt select", func(x, y, l int) int {
			v := int(data[4*(w*y+x)+l])
			if l != 3 && v < []int{128, 112, 96, 80}[l] {
				return 255 - v
			}
			return v
		}},
		{"dup input eq min u0 gt #000000ff max", func(x, y, l int) int {
			if l == 3 || int(data[4*(w*y+x)+l]) > uniform[l] {
				return 255
			}
			return 0
		}},
	}
	const fixture = "library/tests/fixtures/media/compute.hap"
	check := func(t *testing.T, source string, value func(int, int, int) int, out []byte) {
		t.Helper()
		if len(out) != len(data) {
			t.Fatalf("%s returned %d bytes: %q", source, len(out), out)
		}
		for j, v := range out {
			want := value((j/4)%w, (j/4)/w, j%4)
			if int(v) != want {
				t.Fatalf("%s byte %d got %d want %d", source, j, v, want)
			}
		}
	}
	for i, mode := range bothModes {
		t.Run(fmt.Sprint(i), func(t *testing.T) {
			env := installed(t)
			options := append([]string{"--force", "--grant", "argv", "--grant", "stdin", "--grant", "stdout"}, mode...)
			exe := env.build(t, fixture, "compute", options...)
			for _, p := range programs {
				out := command{isolated: true, dir: env.root, stdin: data}.execute(t, exe, p.source)
				if len(out.stderr) != 0 {
					t.Fatalf("%s: %s", p.source, out.stderr)
				}
				check(t, p.source, p.value, out.stdout)
			}
		})
	}
	t.Run("placement", func(t *testing.T) {
		env := installed(t)
		name := deviceName(env.compiler(t, "explain", fixture))
		for _, p := range programs {
			var calls []string
			switch p.source {
			case "@poster":
				calls = []string{"153 arity=1"}
			case "bgra u0 xor":
				calls = []string{"153 arity=2"}
			case "bgra #f3fc0000 and u0 xor #030420ff or":
				calls = []string{"153 arity=2", "153 arity=2"}
			case "dup luma u0 mix":
				calls = []string{"153 arity=3", "612 arity=3"}
			default:
				continue
			}
			out := command{dir: env.root, stdin: data}.execute(t, tool(t), "run", fixture, "--grant", "argv", "--grant", "stdin", "--grant", "stdout", "--gpu-probe", "--", p.source)
			check(t, p.source, p.value, out.stdout)
			if name != "" {
				trace := string(out.stderr)
				if strings.Count(trace, " executed lanes=") != len(calls) {
					t.Fatalf("%s expected %d device submissions, got %s", p.source, len(calls), trace)
				}
				for _, c := range calls {
					requireText(t, trace, name+" executed lanes="+c+" status=0")
				}
			}
		}
	})
}
