package app

import (
	"fmt"
	"strconv"
	"strings"
)

// Build deterministic, independent Hapanta assertions from small Go models.
type algorithmCases struct {
	strings.Builder
	count int
}

func (q *algorithmCases) group(format string, args ...any) {
	fmt.Fprintf(q, "\n%q ⊨\n", fmt.Sprintf(format, args...))
	q.count++
}
func (q *algorithmCases) line(format string, args ...any) {
	fmt.Fprintf(q, "    "+format+"\n", args...)
}

func algorithmCells(x []string) string {
	switch len(x) {
	case 0:
		return "(⍳ 0)"
	case 1:
		return "[" + x[0] + "]"
	}
	return "(" + strings.Join(x, "‿") + ")"
}
func algorithmInts(values []int) string {
	cells := make([]string, len(values))
	for i, x := range values {
		cells[i] = hapantaInteger(x)
	}
	return algorithmCells(cells)
}

func hapantaInteger(x int) string {
	return strings.ReplaceAll(strconv.Itoa(x), "-", "¯")
}
