package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
)

const objectSuffix = ".obj"
const exeSuffix = ".exe"

func link(obj, exe string, libs ...string) {
	linker, runner := os.Args[2], os.Args[6]
	args := []string{"/nologo", "/machine:x64", "/include:main", "/subsystem:console", "/incremental:no", "/stack:8388608", "/out:" + exe}
	for _, dir := range os.Args[3:6] {
		args = append(args, "/libpath:"+dir)
	}
	args = append(args, obj, runner)
	args = append(args, libs...)
	run(linker, append(args, "kernel32.lib", "crypt32.lib")...)
}

func options() []string { return os.Args[7:] }

func inspectObject(m, profile, plan, obj string, first []byte) []string {
	linker := os.Args[2]
	var panels []string
	i := bytes.Index(first[20:180], []byte(".rdata\x00\x00"))
	ensure(i >= 0 && binary.LittleEndian.Uint32(first[i+56:])&0xf00000 == 0x700000, "alignment")
	dump := join(filepath.Dir(linker), "dumpbin.exe")
	meta := run(dump, "/nologo", "/symbols", "/relocations", obj)
	asm := strings.ToLower(run(dump, "/nologo", "/disasm", obj))
	contains(meta, "REL32", "ADDR32NB")
	validate(m, profile, plan, meta, asm)
	if strings.Contains(plan, "saved XMM6-13") {
		offsets := map[string]int64{}
		for _, line := range strings.Split(meta, "\n") {
			before, after, ok := strings.Cut(line, "|")
			if !ok {
				continue
			}
			name := strings.TrimSpace(after)
			if strings.Contains(name, "hapanta_Matrix") {
				n, e := strconv.ParseInt(strings.Fields(before)[1], 16, 64)
				must(e)
				offsets[name] = n
			}
		}
		for _, sym := range []string{"hapanta_Matrix", "hapanta_MatrixD"} {
			delta := offsets["$panel_"+sym] - offsets[sym]
			ensure(delta > 0 && delta < 8192, sym)
			panels = append(panels, fmt.Sprint(delta))
		}
	}
	return panels
}
