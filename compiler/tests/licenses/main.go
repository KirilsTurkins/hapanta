// Command licenses checks the source checkout offline. Run from the repository
// root. Pass -csv to emit a reproducible file-by-file inventory on stdout.
package main

import (
	"bytes"
	"crypto/sha256"
	"encoding/csv"
	"flag"
	"fmt"
	"io"
	"os"
	"os/exec"
	"sort"
	"strconv"
	"strings"
	"unicode/utf8"
)

func main() {
	report := flag.Bool("csv", false, "write the file inventory to standard output")
	flag.Parse()
	var out, summary io.Writer = io.Discard, os.Stdout
	if *report {
		out, summary = os.Stdout, os.Stderr
	}
	if err := audit(out, summary); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}

type identity struct {
	hash [sha256.Size]byte
	size int
}

func audit(out, summary io.Writer) error {
	list, err := exec.Command("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard").Output()
	if err != nil {
		return fmt.Errorf("list files from the checkout root: %w", err)
	}
	names := strings.Split(strings.TrimSuffix(string(list), "\x00"), "\x00")
	sort.Strings(names)
	rows := csv.NewWriter(out)
	if err := rows.Write([]string{"path", "bytes", "sha256", "material", "terms"}); err != nil {
		return err
	}
	seen := map[string]identity{}
	const archive = "tools/benchmarker/results/report.zip"
	var report []byte
	var manifest string
	var problems []string
	for _, file := range names {
		info, err := os.Lstat(file)
		if _, ok := seen[file]; ok || os.IsNotExist(err) {
			continue // A tracked file can have been deleted in this worktree.
		}
		if err != nil {
			return err
		}
		if !info.Mode().IsRegular() {
			problems = append(problems, "review non-regular file "+file)
			continue
		}
		body, err := os.ReadFile(file)
		if err != nil {
			return err
		}
		id := identity{sha256.Sum256(body), len(body)}
		seen[file] = id
		if file == "cmake/NoticeFiles.txt" {
			manifest = string(body)
		}
		s, ok := classify(file)
		if !ok {
			problems = append(problems, "unclassified file "+file)
		}
		digest := fmt.Sprintf("%x", id.hash)
		if want := reviewed[file]; want != "" && want != digest {
			problems = append(problems, "review changed license, notice or header "+file)
		}
		if file == deskFixture {
			body, err = deskJSON(body)
			if err != nil {
				problems = append(problems, fmt.Sprintf("review %s: %v", file, err))
			}
		}
		switch file {
		case archive:
			report = body
		case "tools/benchmarker/results/report.pdf":
			if !bytes.HasPrefix(body, []byte("%PDF-")) || bytes.Contains(body, []byte("/FontFile")) ||
				!pdfCredit(body, author) || !pdfCredit(body, attribution) {
				problems = append(problems, "review benchmark PDF attribution and embedded fonts")
			}
		case "runtime/compression/dictionary.inc":
			if err := checkDictionary(body); err != nil {
				problems = append(problems, err.Error())
			}
			fallthrough
		default:
			if !utf8.Valid(body) || bytes.IndexByte(body, 0) >= 0 {
				problems = append(problems, "review unexpected binary "+file)
			} else if err := checkDeclarations(file, body, s); err != nil {
				problems = append(problems, err.Error())
			}
		}
		if err := rows.Write([]string{file, strconv.Itoa(len(body)), digest, s.material, s.terms}); err != nil {
			return err
		}
	}
	rows.Flush()
	if err := rows.Error(); err != nil {
		return err
	}
	for file := range reviewed {
		if _, ok := seen[file]; !ok {
			problems = append(problems, "missing license, notice or header "+file)
		}
	}
	for file := range components {
		if _, ok := seen[file]; !ok {
			problems = append(problems, "review moved reference data "+file)
		}
	}
	if err := checkManifest(seen, manifest); err != nil {
		problems = append(problems, err.Error())
	}
	if err := checkArchive(archive, report, seen); err != nil {
		problems = append(problems, "benchmark archive: "+err.Error())
	}
	fmt.Fprintf(summary, "Checked %d files.\n", len(seen))
	if len(problems) > 0 {
		sort.Strings(problems)
		return fmt.Errorf("%s", strings.Join(problems, "\n"))
	}
	return nil
}
