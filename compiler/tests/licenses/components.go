package main

import (
	"archive/zip"
	"bytes"
	"compress/gzip"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"io"
	"io/fs"
	"path"
	"regexp"
	"strings"
)

// Reviewed license texts, component notices and unmodified headers. See
// docs/implementation/license-audit.md before updating a digest.
var reviewed = map[string]string{
	"LICENSES/Apache-2.0.txt":                           "c71d239df91726fc519c6eb72d318ec65820627232b2f796219e87dcf35d0ab4",
	"LICENSES/CC-BY-4.0.txt":                            "9e5f1b3c610b9c2da5c313bf81d577a7d1acec686bdb0384edefa6df0f90cd94",
	"LICENSES/MIT-0.txt":                                "e602baf0a33407d4a2abbcf46d9ebeec3d3216fe17034e313b92c74815299fc8",
	"runtime/third_party/msquic/msquic.h":               "c9abfdd02c45910649dd335d6bd82718e4ddd2fdb35fe550567c78f032551e0c",
	"runtime/third_party/msquic/msquic_winuser.h":       "7c54aea27c784bd9f2f609668f7141e299f0e35209015bd559a5ba12aa136d08",
	"LICENSES/MsQuic.txt":                               "fd532481d828e13a0b13ccb598e02338a3617740675a862ee6bdc1541b68e93d",
	"LICENSES/Brotli.txt":                               "3d180008e36922a4e8daec11c34c7af264fed5962d07924aea928c38e8663c94",
	"LICENSES/Opus.txt":                                 "774393c8c2d86702a84ae60d23342ad82673e112eee9ed2930f63bec65c22b83",
	"LICENSES/Go.txt":                                   "911f8f5782931320f5b8d1160a76365b83aea6447ee6c04fa6d5591467db9dad",
	"LICENSES/Go-components.txt":                        "0feb41d23c11dd0a9674de8785a01cd85354760c4dd5c57ed3ddcf3f5da49e06",
	"LICENSES/IETF.txt":                                 "6acd67b73437db439fab13d95aa7ef56f00c34b378acaf092954674973800383",
	"LICENSES/CC0-1.0.txt":                              "a2010f343487d3f7618affe54f789f5487602331c0a8d03f49e9a7c547cf0499",
	"library/packages/text/codecs/INDEX-LICENSE.txt":    "a7434b45ef88071e5fe0ec1f8f4e32a3186d8622939f2e570b043b03eb6ffaf5",
	"library/packages/text/unicode/UNICODE-LICENSE.txt": "e7a93b009565cfce55919a381437ac4db883e9da2126fa28b91d12732bc53d96",
}

// An explicit header takes priority over a path default. Stop for a review
// when a newly declared author or license has no entry in the inventory.
var header = regexp.MustCompile("(?im)^[ \\t]*(?:(?://|/\\*+|\\*|⍝|#|<!--|--)[ \\t]*)?" +
	"(copyright\\b[ \\t:]*[\\pL\\pN(©]|©|SPDX-(?:License-Identifier|FileCopyrightText):|licensed under\\b)[^\\r\\n]*")
var dependencies = regexp.MustCompile("(?m)^[ \\t]*(require|replace)[ \\t(]")

func checkDeclarations(file string, body []byte, s scope) error {
	if (path.Base(file) == "go.mod" || path.Base(file) == "go.work") && dependencies.Match(body) {
		return fmt.Errorf("review Go dependencies and their distribution terms in %s", file)
	}
	// A data table can occupy only a few lines of a larger source module.
	if strings.HasPrefix(file, "library/packages/") && path.Ext(file) == ".hap" {
		for _, notice := range []string{"UNICODE-LICENSE.txt", "INDEX-LICENSE.txt"} {
			if bytes.Contains(body, []byte(notice)) && !strings.Contains(s.terms, notice) {
				return fmt.Errorf("missing %s in the scope of %s", notice, file)
			}
		}
	}
	if s.terms == prose || file == "tools/benchmarker/results/BENCHMARK-NOTICE.txt" {
		if !bytes.Contains(body, []byte(author)) || !bytes.Contains(body, []byte(attribution)) {
			return fmt.Errorf("missing attribution in %s", file)
		}
		if path.Ext(file) != ".svg" && !bytes.Contains(body, []byte(dedication)) {
			return fmt.Errorf("missing raw data dedication in %s", file)
		}
	}
	// checkManifest compares both LICENSE copies with the reviewed texts.
	// Their example copyright lines are part of the license itself.
	if reviewed[file] != "" || path.Base(file) == "LICENSE" || path.Ext(file) == ".md" || isNotice(file) {
		return nil
	}
	for _, line := range header.FindAll(bytes.TrimPrefix(body, []byte("\uFEFF")), -1) {
		if strings.Contains(components[file], "WHATWG") && bytes.Contains(line, []byte("Copyright © WHATWG (Apple, Google, Mozilla, Microsoft)")) {
			continue
		}
		if _, id, ok := strings.Cut(string(line), "SPDX-License-Identifier:"); ok {
			declared := strings.TrimSpace(strings.TrimSuffix(strings.TrimSuffix(id, "-->"), "*/"))
			if declared != s.terms {
				return fmt.Errorf("review explicit license in %s", file)
			}
		} else if !bytes.Contains(line, []byte(author)) {
			return fmt.Errorf("review attribution in %s", file)
		}
	}
	return nil
}

func checkManifest(files map[string]identity, manifest string) error {
	for file, source := range map[string]string{"LICENSE": "LICENSES/Apache-2.0.txt", "docs/LICENSE": "LICENSES/CC-BY-4.0.txt"} {
		if files[file].size == 0 || files[file] != files[source] {
			return fmt.Errorf("expected %s to match %s", file, source)
		}
	}
	if files["LICENSES/NOTICE.txt"].size == 0 {
		return fmt.Errorf("missing component notice LICENSES/NOTICE.txt")
	}
	// Both CMake and the source starter consume one path per line.
	manifest = strings.TrimSuffix(strings.ReplaceAll(manifest, "\r\n", "\n"), "\n")
	included := map[string]bool{}
	for _, file := range strings.Split(manifest, "\n") {
		if files[file].size == 0 || included[file] || !isNotice(file) {
			return fmt.Errorf("missing, invalid or duplicate notice %s", file)
		}
		included[file] = true
	}
	for file := range files {
		if isNotice(file) && !included[file] {
			return fmt.Errorf("missing from cmake/NoticeFiles.txt: %s", file)
		}
	}
	return nil
}

func isNotice(file string) bool {
	return path.Dir(file) == "LICENSES" && path.Ext(file) == ".txt" ||
		strings.HasPrefix(file, "library/packages/") && strings.HasSuffix(file, "-LICENSE.txt")
}

const (
	author      = "Kirils Turkins"
	attribution = "https://creativecommons.org/licenses/by/4.0/"
	dedication  = "https://creativecommons.org/publicdomain/zero/1.0/"
)

// The benchmark PDF can store an ASCII credit as a literal string or as
// UTF-16BE hexadecimal text in the document information dictionary.
func pdfCredit(body []byte, credit string) bool {
	if bytes.Contains(body, []byte(credit)) {
		return true
	}
	var hexText strings.Builder
	for _, c := range credit {
		fmt.Fprintf(&hexText, "%04x", c)
	}
	return bytes.Contains(body, []byte(hexText.String())) || bytes.Contains(body, []byte(strings.ToUpper(hexText.String())))
}

// Check the actual binary words, excluding the transform tables which follow
// them. The digest is for google/brotli v1.1.0 c/common/dictionary.bin.
func checkDictionary(body []byte) error {
	const want = "20e42eb1b511c21806d4d227d07e5dd06877d8ce7b3a817f378f313653f35c70"
	_, data, ok := bytes.Cut(body, []byte("words[][33] = {"))
	words, _, end := bytes.Cut(data, []byte("};"))
	if !ok || !end {
		return fmt.Errorf("missing Brotli dictionary")
	}
	encoded := strings.NewReplacer("\\x", "", "\"", "", ",", "", "\n", "", "\r", "", " ", "").Replace(string(words))
	raw, err := hex.DecodeString(encoded)
	if err != nil || len(raw) != 122784 || fmt.Sprintf("%x", sha256.Sum256(raw)) != want {
		return fmt.Errorf("Brotli dictionary differs from the reviewed data")
	}
	return nil
}

// Only the synthetic desk fixture is compressed. Keep the digest of the
// distributed file and inspect the JSON inside a single bounded stream.
func deskJSON(data []byte) ([]byte, error) {
	input := bytes.NewReader(data)
	reader, err := gzip.NewReader(input)
	if err != nil {
		return nil, err
	}
	defer reader.Close()
	reader.Multistream(false)
	const max = 2 << 20
	body, err := io.ReadAll(io.LimitReader(reader, max+1))
	if err != nil {
		return nil, err
	}
	if len(body) > max || input.Len() != 0 || !json.Valid(body) {
		return nil, fmt.Errorf("expected a single gzip member containing at most 2 MiB of JSON")
	}
	return body, nil
}

// Compare against the inventory, never extract or follow paths from a ZIP.
func checkArchive(file string, data []byte, files map[string]identity) error {
	z, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
	if err != nil {
		return err
	}
	seen := map[string]bool{}
	for _, part := range z.File {
		name := part.Name
		if !fs.ValidPath(name) || strings.ContainsAny(name, "\\:") || seen[name] || !part.Mode().IsRegular() {
			return fmt.Errorf("invalid report entry %q", name)
		}
		seen[name] = true
		expected, ok := files[path.Join(path.Dir(file), name)]
		if !ok || name == path.Base(file) || part.UncompressedSize64 != uint64(expected.size) {
			return fmt.Errorf("unreviewed report entry %q", name)
		}
		r, err := part.Open()
		if err != nil {
			return err
		}
		hash := sha256.New()
		_, err = io.Copy(hash, io.LimitReader(r, int64(expected.size)+1))
		r.Close()
		if err != nil || !bytes.Equal(hash.Sum(nil), expected.hash[:]) {
			return fmt.Errorf("report archive differs from %s", name)
		}
	}
	if !seen["BENCHMARK-NOTICE.txt"] || !seen["report.md"] || !seen["report.pdf"] {
		return fmt.Errorf("report archive is missing the notice or a report edition")
	}
	for member := range files {
		if name, ok := strings.CutPrefix(member, path.Dir(file)+"/"); ok && member != file && !seen[name] {
			return fmt.Errorf("missing report entry %s", name)
		}
	}
	return nil
}
