package app

import (
	"debug/elf"
	"debug/macho"
	"debug/pe"
	"flag"
	"fmt"
	"math/rand"
	"net/netip"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"testing"
)

var uriBaseline = flag.String("uri-baseline", "", "optional previous compiler for URI compatibility")

const uriReport = `Yes true ← "1"
Yes false ← "0"
Report ⟨invalid: offset⟩ ← "!" , std.text.Show offset
Report ⟨reference: r⟩ ←
    marks ← (Yes r.hasAuthority) , (Yes r.hasQuery) , Yes r.hasFragment
    "|" std.text.Join marks‿r.scheme‿r.authority‿r.path‿r.query‿r.fragment‿(std.uri.Render r)
Evaluate line ← Report std.uri.Parse line
`

func TestURI(t *testing.T) {
	t.Run("components", testURIComponents)
	t.Run("iri", testInternationalReferences)
	t.Run("paths", testURIResolution)
	t.Run("imports", testURIImports)
}

func verifyURILines(t *testing.T, program string, inputs, expected []string) string {
	t.Helper()
	ir := checkLineApplication(t, program, inputs, expected)
	excludeText(t, ir, "hp_std_uri_Parse", "hp_std_uri_ReducePath", "hp_std_net_ParseAddress")
	if *uriBaseline != "" {
		t.Run("previous", func(t *testing.T) {
			checkLineAppCompiler(t, *uriBaseline, program, inputs, expected)
		})
	}
	t.Logf("verified %d references", len(inputs))
	return ir
}

type uriComponents struct {
	scheme, authority, path, query, fragment string
	host, search, anchor                     bool
}

func (r uriComponents) encode() (string, string) {
	var b strings.Builder
	if r.scheme != "" {
		b.WriteString(r.scheme + ":")
	}
	flags := "000"
	if r.host {
		flags = "100"
		b.WriteString("//" + r.authority)
	}
	b.WriteString(r.path)
	if r.search {
		flags = flags[:1] + "10"
		b.WriteString("?" + r.query)
	}
	if r.anchor {
		flags = flags[:2] + "1"
		b.WriteString("#" + r.fragment)
	}
	raw := b.String()
	return raw, strings.Join([]string{flags, r.scheme, r.authority, r.path, r.query, r.fragment, raw}, "|")
}

func testURIComponents(t *testing.T) {
	var inputs, expected []string
	good := func(r uriComponents) {
		word, answer := r.encode()
		inputs = append(inputs, word)
		expected = append(expected, answer)
	}
	bad := func(prefix, suffix string) {
		inputs = append(inputs, prefix+suffix)
		expected = append(expected, "!"+strconv.Itoa(len(prefix)))
	}
	// Exercise all component boundaries around the single-path shortcut.
	// Keep escaped delimiters and repeated interior slashes as written.
	for _, n := range []int{1, 2, 31, 32, 33, 2047, 2048, 2049} {
		path := "/" + strings.Repeat("a", n-1)
		good(uriComponents{path: path})
		good(uriComponents{path: path, search: true})
		good(uriComponents{path: path, anchor: true, fragment: "a?b"})
		good(uriComponents{path: path + "%2f%3F%23/./../@a:b"})
		bad(path, "%x0")
		bad(path, "%")
		bad(path, "é")
	}
	for c := byte(32); c < 127; c++ {
		switch {
		case strings.ContainsRune("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~!$&'()*+,;=:@/", rune(c)):
			good(uriComponents{path: "/a" + string(c) + "z"})
		case c == '?':
			good(uriComponents{path: "/a", search: true, query: "z"})
		case c == '#':
			good(uriComponents{path: "/a", anchor: true, fragment: "z"})
		default:
			bad("/a", string(c)+"z")
		}
	}
	good(uriComponents{host: true, authority: "example", path: "/a"})
	good(uriComponents{host: true, path: "/a"})
	rng := rand.New(rand.NewSource(2986))
	choose := func(items ...string) string { return items[rng.Intn(len(items))] }
	for i := 0; i < 384; i++ {
		var v6 [16]byte
		_, _ = rng.Read(v6[:])
		authority := choose("", "host", "user:pw@server:", "a%3Ab@a_b.c:0080", "[::1]:90", "[::ffff:192.0.2.1]",
			"[V12.b:c!$]", "[va.:::]", "%20:123456", "u@["+netip.AddrFrom16(v6).String()+"]:123")
		r := uriComponents{scheme: choose("", "a", "A+bd.E-f7", "x", "https"), host: rng.Intn(2) == 0, search: rng.Intn(2) == 0, anchor: rng.Intn(2) == 0}
		if r.host {
			r.authority = authority
		}
		r.path = choose("", "/", "/x//b:%25/./", "/%FF/%00", "/*(),;=!$%20&'@+~")
		if !r.host && i%4 == 0 {
			r.path = choose("abc", "../q", "%3F", "./:", "~/a:b")
		}
		if r.search {
			r.query = choose("", "?q/?:@a=b&raw=%23", "x=1&x=2", "+%3D")
		}
		if r.anchor {
			r.fragment = choose("", "?=z", ":///?%23+", "!$&'()*+,;=")
		}
		good(r)
	}
	for _, s := range []string{"", ":", "?", "#", "?#", "//", "//:", "//?", "///", "///#", "@", "/////", "a:b", "abc/def:g"} {
		switch s {
		case ":":
			bad("", s)
		case "?":
			good(uriComponents{search: true})
		case "#":
			good(uriComponents{anchor: true})
		case "?#":
			good(uriComponents{search: true, anchor: true})
		case "//":
			good(uriComponents{host: true})
		case "//:":
			good(uriComponents{host: true, authority: ":"})
		case "//?":
			good(uriComponents{host: true, search: true})
		case "///":
			good(uriComponents{host: true, path: "/"})
		case "///#":
			good(uriComponents{host: true, path: "/", anchor: true})
		case "/////":
			good(uriComponents{host: true, path: "///"})
		case "a:b":
			good(uriComponents{scheme: "a", path: "b"})
		default:
			good(uriComponents{path: s})
		}
	}
	for _, pair := range [][2]string{
		{"", "7x:demo"}, {"x", "_:data"}, {"", "://foo"}, {"a", "!:b"},
		{"//", "[]"}, {"//", "[::1"}, {"//[", "1:2:3]"}, {"//[", "1.2.3.4]"}, {"//[", ":::]"},
		{"//[", "::ffff:001.2.3.4]"}, {"//[", "fe80::1%25zone]"}, {"//[", "v.]"}, {"//[", "v1.]"},
		{"//[v", "g.x]"}, {"//[va", "Z.q]"}, {"//[v1.a", "%20]"}, {"//[::1]", "bad"},
		{"//user@a", "@b"}, {"//host:80", ":1"}, {"//[::]:0", "+"}, {"//h", "%2G/x"},
		{"x://name:a@example/:", "%"}, {"x://u", " 3@server"}, {"x://user@", "[bad"},
		{"/good%21/path%ff?valid#bad", "#"}, {"x://h/a?b#c", "#d"}, {"//host/", "λ"}, {"a/", "🐈"},
	} {
		bad(pair[0], pair[1])
	}
	for _, prefix := range []string{"x://u", "x://u@h", "/r/", "x://host/p?x=", "x://h?z#ok"} {
		for _, fail := range []string{"%", "%A", "%GG", "%0x", "%%AA", "%#", "%/", "%?", " ", "\\", "^", "|", "\x00", "\x01", "[", "]", "{", "}", "λ", "🙂"} {
			bad(prefix, fail)
		}
	}
	for a := 0; a < 256; a++ {
		good(uriComponents{scheme: "scheme", path: fmt.Sprintf("/x%%%02x%%2F", a)})
	}
	good(uriComponents{path: strings.Repeat("/a%2fb", 2500), search: true, query: strings.Repeat("?%23", 1700)})
	bad("/"+strings.Repeat("%41", 5000), "%x0[]")
	ir := verifyURILines(t, uriReport, inputs, expected)
	requireText(t, ir, "hp_byte_query ")
}

// A forward, destructive stack models RFC 3986 section 5.2.4.
// The Hapanta implementation uses a reverse scan over segment classes.
func cleanReferencePath(path string) string {
	var out []string
	for len(path) != 0 {
		switch {
		case strings.HasPrefix(path, "../"):
			path = path[3:]
		case strings.HasPrefix(path, "./"):
			path = path[2:]
		case strings.HasPrefix(path, "/./"):
			path = path[2:]
		case path == "/.":
			path = "/"
		case strings.HasPrefix(path, "/../") || path == "/..":
			if path == "/.." {
				path = "/"
			} else {
				path = path[3:]
			}
			if len(out) > 0 {
				out = out[:len(out)-1]
			}
		case path == "." || path == "..":
			path = ""
		default:
			n := 1
			for n < len(path) && path[n] != '/' {
				n++
			}
			out = append(out, path[:n])
			path = path[n:]
		}
	}
	return strings.Join(out, "")
}

func testURIResolution(t *testing.T) {
	var inputs, expected []string
	escaped := []string{"s:segment/..//peer/a", "s:/.///triple", "s:a/..//?query#fragment"}
	guarded := []string{"s:/.//peer/a", "s:/.///triple", "s:/.//?query#fragment"}
	add := func(ref, want string) { inputs = append(inputs, ref); expected = append(expected, want) }
	for _, pair := range [][2]string{
		{"", "http://host/a/b?old"}, {"?", "http://host/a/b?"}, {"#", "http://host/a/b?old#"}, {"?#", "http://host/a/b?#"},
		{"#x", "http://host/a/b?old#x"}, {"?x?y", "http://host/a/b?x?y"}, {"//peer/./a/.", "http://peer/a/"},
		{"///a", "http:///a"}, {"//", "http://"}, {"./", "http://host/a/"}, {"../", "http://host/"},
		{"%2E%2E/a%2Fb", "http://host/a/%2E%2E/a%2Fb"}, {"../../../x", "http://host/x"},
		{"other:a/..", "other:/"}, {"other:../a", "other:a"}, {"other:x/../b", "other:/b"},
	} {
		add(pair[0], pair[1])
	}
	rng := rand.New(rand.NewSource(419))
	set := []string{"", ".", "..", "...", "ab", "x:y", "%2f", "%2E", "%2e%2e", ";p", "u@v", "%3F"}
	for i := 0; i < 576; i++ {
		parts := make([]string, 1+rng.Intn(19))
		for j := range parts {
			parts[j] = set[rng.Intn(len(set))]
		}
		tail := strings.Join(parts, "/")
		suffix := "?q=../x/./#./%2E"
		var raw, prefix, path string
		switch i % 4 {
		case 0:
			raw = "s:segment/" + tail
			prefix = "s:"
			path = "segment/" + tail
		case 1:
			raw = "./" + tail
			prefix = "http://host"
			path = "/a/" + raw
		case 2:
			raw = "//other/" + tail
			prefix = "http://other"
			path = "/" + tail
		case 3:
			raw = "/a/" + tail
			prefix = "http://host"
			path = raw
		}
		cleaned := cleanReferencePath(path)
		if prefix == "s:" && strings.HasPrefix(cleaned, "//") {
			escaped = append(escaped, raw+suffix)
			guarded = append(guarded, prefix+"/."+cleaned+suffix)
		} else {
			add(raw+suffix, prefix+cleaned+suffix)
		}
	}
	add(strings.Repeat("a/../", 4097)+"end", "http://host/a/end")
	add(strings.Repeat("a/", 4097)+strings.Repeat("../", 4098), "http://host/")
	const program = `Ref x ← (std.uri.Parse x).reference
base ← Ref "http://host/a/b?old"
Evaluate line ← std.uri.Render base std.uri.Resolve Ref line
`
	ir := verifyURILines(t, program, inputs, expected)
	// Earlier implementations could resolve a path into components
	// that rejected their own rendering. It must remain a path.
	t.Run("doubleSlash", func(t *testing.T) {
		checkLineApplication(t, program, escaped, guarded)
		t.Logf("verified %d double-slash paths", len(escaped))
	})
	requireText(t, ir, "hp_step_reduce ")
}

func testURIImports(t *testing.T) {
	app := source(t, `⎕ Main env ⇐
    ⟨reference: r⟩ ↞ std.uri.Parse env.argv[0]
    display ← ⎕ std.io.console.Print std.uri.Render r
    0
`)
	exe := filepath.Join(t.TempDir(), executableName("parse"))
	run(t, "build", app, "--grant", "argv", "-o", exe)
	const word = "https://[::1]:8090/a/%2e?x#"
	checkLines(t, execute(t, false, exe, word), []string{word})
	// Import inspection follows the deployed image format. Pure URI
	// parsing and rendering must work without DNS or a network client.
	if runtime.GOOS != "windows" {
		var symbols []string
		var err error
		if runtime.GOOS == "linux" {
			binary, e := elf.Open(exe)
			if e != nil {
				t.Fatal(e)
			}
			defer binary.Close()
			symbols, err = binary.ImportedLibraries()
		} else {
			binary, e := macho.Open(exe)
			if e != nil {
				t.Fatal(e)
			}
			defer binary.Close()
			symbols, err = binary.ImportedLibraries()
		}
		if err != nil {
			t.Fatal(err)
		}
		excludeText(t, strings.ToLower(strings.Join(symbols, "\n")), "libcurl", "libcares", "libresolv", "cfnetwork", "network.framework")
		return
	}
	binary, err := pe.Open(exe)
	if err != nil {
		t.Fatal(err)
	}
	defer binary.Close()
	symbols, err := binary.ImportedSymbols()
	if err != nil {
		t.Fatal(err)
	}
	imports := strings.ToUpper(strings.Join(symbols, "\n"))
	requireText(t, imports, ":KERNEL32.DLL")
	excludeText(t, imports, ":WS2_32.DLL", ":WINHTTP.DLL", ":WININET.DLL", ":DNSAPI.DLL")
}

// Compare the scalar range boundaries with Go's UTF-8 conversion. Preserve
// escaped ASCII and ill-formed subsequences as their exact input octets.
func testInternationalReferences(t *testing.T) {
	const runner = `Evaluate line ←
    ⟨iri: restored⟩ ↞ std.uri.iri.FromUri line
    ⟨reference: r⟩ ↞ std.uri.iri.Parse restored
    ⟨uri: encoded⟩ ↞ std.uri.iri.ToUri std.uri.iri.Render r
    encoded ≢ line : "failed round trip"
    restored
`
	var inputs, want []string
	percent := func(s string) string {
		var b strings.Builder
		for _, v := range []byte(s) {
			fmt.Fprintf(&b, "%%%02X", v)
		}
		return b.String()
	}
	add := func(x rune) {
		word := string(x)
		spelled := percent(word)
		// RFC 3987 section 2.2 has separate ucschar and iprivate ranges.
		visible := x >= 0xa0 && x <= 0xd7ff || x >= 0xf900 && x <= 0xfdcf ||
			x >= 0xfdf0 && x <= 0xffef ||
			(x >= 0x10000 && x <= 0xdfffd || x >= 0xe1000 && x <= 0xefffd) && x&0xffff < 0xfffe
		private := x >= 0xe000 && x <= 0xf8ff || x >= 0xf0000 && x&0xffff < 0xfffe
		path, query := spelled, spelled
		if visible {
			path = word
		}
		if visible || private {
			query = word
		}
		makeRef := func(p, q string) string {
			return "https://example.net/%2f" + p + "/%FF" + p + "?%41=" + q + "#" + p
		}
		inputs = append(inputs, makeRef(spelled, spelled))
		want = append(want, makeRef(path, query))
	}
	for _, x := range []rune{0, 47, 63, 127, 128, 159, 160, 0x7ff, 0x800, 0xd7ff, 0xe000, 0xf8ff, 0xf900, 0xfdcf, 0xfdd0, 0xfdef, 0xfdf0, 0xffef, 0xfff0, 0xfffd, 0xfffe, 0xffff, 0x10000, 0xdfffd, 0xe0000, 0xe0fff, 0xe1000, 0xefffd, 0xf0000, 0x10fffd} {
		add(x)
	}
	for plane := rune(1); plane <= 16; plane++ {
		for _, offset := range []rune{0, 1, 0x1af, 0xfffd, 0xfffe, 0xffff} {
			add(plane<<16 | offset)
		}
	}
	for _, bad := range []string{"%C0%AF", "%ED%A0%80", "%E8%80", "%F4%90%80%80", "%81%BF", "%C3%2F%A9", "%E0%A0%41", "%E0%80%80", "%E0/%BF", "%F0%90%80"} {
		inputs = append(inputs, "/"+bad+"%E2%82%AC/%CE%BB"+bad)
		want = append(want, "/"+bad+"€/λ"+bad)
	}
	verifyURILines(t, runner, inputs, want)
}
