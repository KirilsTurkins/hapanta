package repository

import (
	"bufio"
	"io"
	"strconv"
	"strings"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

type Database struct {
	in  *bufio.Reader
	out io.Writer
}

func (r *Database) query(sql string, args ...any) []string {
	var line strings.Builder
	line.WriteString(sql)
	for _, arg := range args {
		switch v := arg.(type) {
		case int:
			line.WriteString("\ti")
			line.WriteString(strconv.Itoa(v))
		case string:
			line.WriteString("\ts")
			line.WriteString(v)
		default:
			panic("unsupported SQL value")
		}
	}
	line.WriteByte('\n')
	if _, err := io.WriteString(r.out, line.String()); err != nil {
		return []string{"FAIL"}
	}
	result, err := r.in.ReadString('\n')
	if err != nil {
		return []string{"FAIL"}
	}
	return strings.Split(strings.TrimSuffix(result, "\n"), "\t")
}

func Open(in io.Reader, out io.Writer) *Database { return &Database{bufio.NewReader(in), out} }
func (r *Database) Begin() bool                  { return r.query("BEGIN")[0] == "OK" }
func (r *Database) Rollback() bool               { return r.query("ROLLBACK")[0] == "OK" }
func (r *Database) Commit() bool                 { return r.query("COMMIT")[0] == "OK" }

func writeResult(row []string, conflict string, reason domain.Failure) error {
	switch row[0] {
	case "OK":
		return nil
	case conflict:
		return reason
	default:
		return domain.Storage
	}
}
