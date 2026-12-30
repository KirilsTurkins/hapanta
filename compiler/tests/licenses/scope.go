package main

import (
	"path"
	"strings"
)

// Keep separate terms for a file and data incorporated into it. These are
// the repository's declared scopes, not a guess about the origin of text.
type scope struct {
	material string
	terms    string
}

const (
	code        = "Apache-2.0"
	prose       = "CC-BY-4.0"
	examples    = "MIT-0"
	deskFixture = "tools/benchmarker/fixtures/desk.json.gz"
)

var components = map[string]string{
	"compiler/analysis/language.cpp":                       "generated glyph readings (CC-BY-4.0) and examples (MIT-0)",
	"runtime/compression/dictionary.inc":                   "Brotli.txt, IETF.txt",
	"runtime/compression/zstd.cpp":                         "IETF.txt",
	"runtime/media/opus.cpp":                               "Opus.txt, IETF.txt",
	"compiler/tests/app/header_codes_test.go":              "IETF.txt",
	"compiler/tests/app/infrastructure_test.go":            "BLAKE3 test vector, CC0-1.0",
	"library/tests/cases/security/crypto.hap":              "Go x/crypto test vectors, BSD-3-Clause, Go.txt",
	"library/packages/web/http/compression/huffman.hap":    "IETF.txt",
	"library/packages/web/http/compression/tables.hap":     "IETF.txt",
	"library/packages/directory/ldap/schema/tables.hap":    "IETF.txt, UNICODE-LICENSE.txt",
	"library/packages/network/printing/mib/registry.hap":   "IETF.txt",
	"library/packages/messaging/mail/mime/registry.hap":    "IANA registry, CC0-1.0",
	"library/packages/network/telemetry/flow/registry.hap": "IANA registry, CC0-1.0",
	"library/packages/text/language/registry.hap":          "IANA registry, CC0-1.0",
	"library/packages/time/civil/tzdb.hap":                 "IANA public-domain transition data",
	"library/packages/text/codecs/east.hap":                "WHATWG, BSD-3-Clause, INDEX-LICENSE.txt",
	"library/packages/text/codecs/pages.hap":               "WHATWG, BSD-3-Clause, INDEX-LICENSE.txt",
}

func classify(file string) (scope, bool) {
	switch file {
	case "LICENSE", "docs/LICENSE", "tools/benchmarker/results/BENCHMARK-NOTICE.txt", "library/packages/text/codecs/INDEX-LICENSE.txt",
		"library/packages/text/unicode/UNICODE-LICENSE.txt":
		return scope{"license or notice", file}, true
	case "assets/hapanta-icon.svg", "assets/hapanta-workspace-icon.svg", "assets/hapanta-package-icon.svg",
		"tools/starters/templates/backend/resources/app-icon.svg",
		"tools/starters/templates/cli/resources/app-icon.svg",
		"tools/starters/templates/desktop/resources/app-icon.svg":
		return scope{"project mark", "excluded from project grants"}, true
	case "assets/hapanta-arrays.svg":
		return scope{"README illustration", prose}, true
	case "tools/installer/bootstrap.sh", "tools/installer/sample/docs/guide.txt":
		return scope{"installer bootstrap and sample resource", code}, true
	case "tools/textmate/tests.js", "tools/textmate/bundle.js":
		return scope{"TextMate tooling", code}, true
	case "runtime/platform/posix/deployment.inc", "runtime/standard/system/deployment_windows.inc":
		return scope{"platform deployment code", code}, true
	case deskFixture, "tools/benchmarker/fixtures/answers.json", "tools/benchmarker/fixtures/tokens.json":
		return scope{"synthetic benchmark dataset", "CC0-1.0"}, true
	case "compiler/tests/regression/numerics.hap", "compiler/tests/regression/vocabulary.hap":
		return scope{"example fixture", examples}, true
	case "CMakeLists.txt", "VERSION.txt", "tools/launcher/go.work", "cmake/NoticeFiles.txt", ".clang-format", ".clang-tidy",
		".editorconfig", ".gitignore", ".gitattributes", "tools/starters/operations/.gitignore":
		return scope{"project configuration", code}, true
	}
	if path.Dir(file) == "LICENSES" && path.Ext(file) == ".txt" {
		return scope{"license or notice", file}, true
	}
	if strings.HasPrefix(file, "runtime/third_party/msquic/") && reviewed[file] != "" {
		return scope{"Microsoft MsQuic v2.5.9", "MIT, MsQuic.txt"}, true
	}
	if strings.Contains("/"+file, "/third_party/") || strings.Contains("/"+file, "/vendor/") {
		return scope{}, false
	}
	if data := components[file]; data != "" {
		return scope{"project implementation plus reference data", code + " with " + data}, true
	}
	if path.Dir(file) == "library/packages/text/unicode" {
		switch path.Base(file) {
		case "caseprops.hap", "category.hap", "cellprops.hap", "directions.hap", "idnaprops.hap",
			"sentenceprops.hap", "text.hap", "ucd.hap", "wordprops.hap":
			return scope{"Unicode tables", code + " with Unicode-3.0 data, UNICODE-LICENSE.txt"}, true
		}
	}
	const results = "tools/benchmarker/results/"
	if name, ok := strings.CutPrefix(file, results); ok {
		switch name {
		case "report.md", "report.pdf", "overview.svg":
			return scope{"benchmark report or chart", prose}, true
		case "run.json", "samples.csv", "http-dataset.json":
			return scope{"original raw benchmark dataset", "CC0-1.0"}, true
		case "report.zip":
			return scope{"portable benchmark report", "CC-BY-4.0 charts and reports, CC0-1.0 original raw datasets"}, true
		}
		if path.Dir(name) == "charts" && path.Ext(name) == ".svg" {
			return scope{"benchmark report or chart", prose}, true
		}
		return scope{}, false
	}
	if path.Ext(file) == ".md" {
		return scope{"documentation", prose + " prose, " + examples + " original illustrative snippets"}, true
	}
	if strings.HasPrefix(file, "compiler/tests/machine/embedding/") ||
		strings.HasPrefix(file, "compiler/tests/regression/telemetry/") ||
		strings.HasPrefix(file, "compiler/tests/regression/workspace/") {
		return scope{"example fixture", examples}, path.Ext(file) == ".hap" || path.Ext(file) == ".cpp"
	}
	switch path.Ext(file) {
	case ".hap", ".hpp", ".cpp", ".h", ".c", ".mm", ".S", ".go", ".rs", ".java", ".sql",
		".cmake", ".manifest", ".mod", ".json", ".properties", ".rc", ".def", ".in", ".gitignore", ".yml":
		return scope{"project code or configuration", code}, true
	}
	return scope{}, false
}
