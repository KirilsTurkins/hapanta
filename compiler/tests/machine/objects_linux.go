package main

import (
	"bytes"
	"debug/elf"
	"fmt"
	"os"
	"strconv"
	"strings"
)

const objectSuffix = ".o"
const exeSuffix = ""

func options() []string { return os.Args[4:] }

func link(obj, exe string, libs ...string) {
	args := []string{"-pie", "-pthread", "-Wl,-z,relro,-z,now,-z,noexecstack,-z,text", "-o", exe, obj, os.Args[3]}
	run(os.Args[2], append(args, libs...)...)
}

// Strip jump annotations before sharing the instruction checks with
// dumpbin. An annotation such as <hapanta_Foo+0x34> is not a new symbol.
func disassemble(obj string) (string, map[string][]uint64) {
	var body strings.Builder
	labels := map[string][]uint64{}
	label := ""
	for _, line := range strings.Split(run("objdump", "-wd", "-Mintel", "--no-show-raw-insn", obj), "\n") {
		if _, rest, ok := strings.Cut(line, " <"); ok && strings.HasSuffix(rest, ">:") {
			label = strings.TrimSuffix(rest, ">:")
			body.WriteString(label + ":\n")
			continue
		}
		off, op, ok := strings.Cut(strings.TrimSpace(line), ":")
		if !ok || label == "" {
			continue
		}
		pc, err := strconv.ParseUint(off, 16, 64)
		must(err)
		labels[label] = append(labels[label], pc)
		op, _, _ = strings.Cut(op, "<")
		op, _, _ = strings.Cut(op, "#")
		body.WriteString(op + "\n")
	}
	return strings.ToLower(body.String()), labels
}

// Decode the actual frame table with the host's independent binutils.
// The matrix panel grows the stack and then saves eight registers.
// Every row must begin on the *next* machine instruction after a save.
func panelFrames(frames, name string, pcs []uint64) {
	ensure(len(pcs) >= 10, "missing panel instructions: ", name)
	marker := fmt.Sprintf(" pc=%016x..", pcs[0])
	_, rest, ok := strings.Cut(frames, marker)
	ensure(ok, "missing matrix unwind data for ", name)
	chunk, _, _ := strings.Cut(rest, "\n\n")
	lines := strings.Split(chunk, "\n")
	ensure(len(lines) >= 12, "incomplete frame table for ", name)
	header := strings.Fields(lines[1])
	ensure(len(header) == 11, "missing saved register columns: ", lines[1])
	for phase := 0; phase <= 9; phase++ {
		row := strings.Fields(lines[2+phase])
		ensure(len(row) == len(header), "unexpected unwind row: ", row)
		pc, err := strconv.ParseUint(row[0], 16, 64)
		must(err)
		cfa := "rsp+192"
		if phase == 0 {
			cfa = "rsp+8"
		}
		ensure(pc == pcs[phase] && row[1] == cfa && row[2] == "c-8", "wrong return or stack rule: ", row)
		for i := 0; i < 8; i++ {
			rule := "u"
			if i+1 < phase {
				rule = fmt.Sprintf("c-%d", 144-i*16)
			}
			ensure(header[3+i] == fmt.Sprintf("xmm%d", i+6) && row[3+i] == rule, "wrong saved register in ", name, " at ", row)
		}
	}
}

func inspectObject(m, profile, plan, obj string, first []byte) []string {
	f, err := elf.NewFile(bytes.NewReader(first))
	must(err)
	defer f.Close()
	ensure(f.Type == elf.ET_REL && f.Machine == elf.EM_X86_64, "wrong ELF target")
	for _, name := range []string{".text", ".rodata"} {
		s := f.Section(name)
		ensure(s != nil && s.Addralign == 64 && s.Offset%64 == 0, "alignment of ", name)
	}
	meta := run("readelf", "-rsW", obj)
	contains(meta, "R_X86_64_PC32", ".rela.text", ".rela.eh_frame")
	asm, labels := disassemble(obj)
	validate(m, profile, plan, meta, asm)
	if strings.Contains(plan, "saved XMM6-13") {
		frames := run("readelf", "--debug-dump=frames-interp", obj)
		for _, sym := range []string{"hapanta_Matrix", "hapanta_MatrixD"} {
			panel := "$panel_" + sym
			panelFrames(frames, panel, labels[panel])
			ensure(len(labels[sym]) > 0 && labels[panel][0] > labels[sym][0] && labels[panel][0]-labels[sym][0] < 8192, "unexpected panel placement ", sym)
		}
		fmt.Println("20 matrix prologue unwind checks passed")
	}
	return nil
}
