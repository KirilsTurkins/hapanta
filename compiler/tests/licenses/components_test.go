package main

import (
	"archive/zip"
	"bytes"
	"compress/gzip"
	"crypto/sha256"
	"strings"
	"testing"
)

func TestScopeBoundaries(t *testing.T) {
	for file, want := range map[string]string{
		"assets/hapanta-icon.svg":                                 "excluded from project grants",
		"tools/starters/templates/backend/resources/app-icon.svg": "excluded from project grants",
		"tools/starters/templates/cli/resources/app-icon.svg":     "excluded from project grants",
		"tools/starters/templates/desktop/resources/app-icon.svg": "excluded from project grants",
		"tools/benchmarker/results/run.json":                      "CC0-1.0",
		deskFixture:                                               "CC0-1.0",
		"tools/benchmarker/fixtures/tokens.json":                  "CC0-1.0",
		"tools/benchmarker/fixtures/answers.json":                 "CC0-1.0",
		"tools/benchmarker/results/charts/micro.svg":              prose,
		"compiler/tests/machine/embedding/host.cpp":               examples,
		"compiler/tests/regression/workspace/main.hap":            examples,
		"compiler/tests/regression/other.hap":                     code,
		"library/packages/text/unicode/text.hap":                  code + " with Unicode-3.0 data, UNICODE-LICENSE.txt",
		"compiler/tests/app/infrastructure_test.go":               code + " with BLAKE3 test vector, CC0-1.0",
		"tools/installer/bootstrap.sh":                            code,
		"tools/installer/sample/docs/guide.txt":                   code,
		"runtime/platform/posix/deployment.inc":                   code,
		"runtime/standard/system/deployment_windows.inc":          code,
		"runtime/third_party/msquic/msquic.h":                     "MIT, MsQuic.txt",
	} {
		if got, ok := classify(file); !ok || got.terms != want {
			t.Errorf("%s: got %q, want %q", file, got.terms, want)
		}
	}
	for _, file := range []string{"vendor/new.go", "runtime/third_party/other.h", "runtime/standard/system/other.inc", "assets/font.woff", "tools/benchmarker/results/other.json"} {
		if _, ok := classify(file); ok {
			t.Errorf("unreviewed material accepted: %s", file)
		}
	}
}

func TestNewDeclarations(t *testing.T) {
	s, _ := classify("example.hap")
	if err := checkDeclarations("example.hap", []byte("⍝ SPDX-License-Identifier: Apache-2.0\ncopyright ← \"© \" , author"), s); err != nil {
		t.Fatal(err)
	}
	for _, file := range []string{"LICENSE", "docs/LICENSE"} {
		text, _ := classify(file)
		if err := checkDeclarations(file, []byte("   Licensed under the Apache License, Version 2.0"), text); err != nil {
			t.Fatal(err)
		}
	}
	for file, body := range map[string]string{
		"go.mod":                          "module local.test/examples\nrequire other.test/sample v1.0.0",
		"tools/launcher/go.work":          "go 1.22\nreplace other.test/sample => ../external",
		"example.hap":                     "⍝ SPDX-License-Identifier: MIT",
		"example.go":                      "// Copyright 2020 Other Author",
		"example.h":                       "/*\n  Copyright (c) Other Author\n*/",
		"example.cpp":                     "\uFEFF// SPDX-FileCopyrightText: Other Author",
		"example.sql":                     "-- SPDX-License-Identifier: MIT",
		"runtime/media/opus.cpp":          "// Copyright 2020 Other Author",
		"library/packages/text/new.hap":   "⍝ See UNICODE-LICENSE.txt.",
		"library/packages/text/other.hap": "⍝ See INDEX-LICENSE.txt.",
	} {
		if err := checkDeclarations(file, []byte(body), s); err == nil {
			t.Errorf("missed declaration in %s", file)
		}
	}
}

func TestDeskData(t *testing.T) {
	pack := func(data string) []byte {
		t.Helper()
		var b bytes.Buffer
		w := gzip.NewWriter(&b)
		if _, err := w.Write([]byte(data)); err != nil {
			t.Fatal(err)
		}
		if err := w.Close(); err != nil {
			t.Fatal(err)
		}
		return b.Bytes()
	}
	good := pack("{}")
	if body, err := deskJSON(good); err != nil || string(body) != "{}" {
		t.Fatalf("valid fixture: %v", err)
	}
	for _, invalid := range [][]byte{
		good[:len(good)-1], bytes.Repeat(good, 2), pack("invalid"), pack(strings.Repeat(" ", 2<<20) + "{}"),
	} {
		if _, err := deskJSON(invalid); err == nil {
			t.Error("accepted invalid desk fixture")
		}
	}
	if _, ok := classify("tools/benchmarker/fixtures/other.json.gz"); ok {
		t.Fatal("accepted unreviewed archive")
	}
}

func TestStandaloneCredits(t *testing.T) {
	const root = "tools/benchmarker/results/"
	credit := author + " " + attribution
	for file, want := range map[string]string{
		"assets/hapanta-arrays.svg":   credit,
		root + "charts/micro.svg":     credit,
		root + "BENCHMARK-NOTICE.txt": credit + " " + dedication,
		root + "report.md":            credit + " " + dedication,
	} {
		s, ok := classify(file)
		if !ok {
			t.Fatal(file)
		}
		if err := checkDeclarations(file, []byte(want), s); err != nil {
			t.Fatal(err)
		}
		for _, missing := range []string{author, attribution, dedication} {
			incomplete := bytes.ReplaceAll([]byte(want), []byte(missing), nil)
			if len(incomplete) < len(want) && checkDeclarations(file, incomplete, s) == nil {
				t.Errorf("accepted %s without %s", file, missing)
			}
		}
	}
}

func TestPDFCredit(t *testing.T) {
	for _, value := range []string{"(CC BY)", "<FEFF00430043002000420059>"} {
		if !pdfCredit([]byte(value), "CC BY") || pdfCredit([]byte(value), "CC0") {
			t.Errorf("unexpected credit in %s", value)
		}
	}
}

func TestManifest(t *testing.T) {
	const root = "LICENSES/NOTICE.txt\r\nLICENSES/Apache-2.0.txt\r\nLICENSES/CC-BY-4.0.txt\r\n"
	const local = "library/packages/text/unicode/UNICODE-LICENSE.txt"
	files := map[string]identity{
		"LICENSE": {size: 1}, "LICENSES/Apache-2.0.txt": {size: 1},
		"docs/LICENSE": {size: 2}, "LICENSES/CC-BY-4.0.txt": {size: 2},
		"LICENSES/NOTICE.txt": {size: 3}, local: {size: 4},
	}
	if err := checkManifest(files, root+local); err != nil {
		t.Fatal(err)
	}
	for _, list := range []string{root, root + local + "\n" + local, root + local + "\nLICENSE", root + " " + local} {
		if checkManifest(files, list) == nil {
			t.Errorf("accepted invalid notice manifest %q", list)
		}
	}
	files["docs/LICENSE"] = identity{size: 2, hash: sha256.Sum256([]byte("xx"))}
	if checkManifest(files, root+local) == nil {
		t.Fatal("accepted a different documentation license with the same length")
	}
}

func TestReportArchive(t *testing.T) {
	const report = "results/report.zip"
	names := []string{"report.md", "report.pdf", "BENCHMARK-NOTICE.txt"}
	files := map[string]identity{}
	for _, name := range names {
		files["results/"+name] = identity{sha256.Sum256([]byte(name)), len(name)}
	}
	check := func(parts []string) error {
		t.Helper()
		var data bytes.Buffer
		z := zip.NewWriter(&data)
		for _, name := range parts {
			w, err := z.Create(name)
			if err != nil {
				t.Fatal(err)
			}
			if _, err := w.Write([]byte(name)); err != nil {
				t.Fatal(err)
			}
		}
		if err := z.Close(); err != nil {
			t.Fatal(err)
		}
		return checkArchive(report, data.Bytes(), files)
	}
	if err := check(names); err != nil {
		t.Fatal(err)
	}
	for _, parts := range [][]string{names[:2], append(names, "report.md"), append(names, "other.txt"), append(names, "../report.pdf")} {
		if err := check(parts); err == nil {
			t.Errorf("accepted %v", parts)
		}
	}
	files["results/report.md"] = identity{size: len("report.md")}
	if err := check(names); err == nil {
		t.Fatal("accepted a different report with the same length")
	}
}
