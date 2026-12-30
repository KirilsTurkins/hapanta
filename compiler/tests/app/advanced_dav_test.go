package app

import (
	"bufio"
	"bytes"
	"encoding/hex"
	"encoding/xml"
	"io"
	"net/http"
	"strings"
	"testing"
)

// Use independent HTTP and XML readers so matching bugs in the library
// serializers and parsers cannot make a round trip pass.
func TestAdvancedWebDAV(t *testing.T) {
	env := installed(t)
	exe := env.build(t, "library/tests/fixtures/web/advanced-dav.hap", "dav", "--grant", "stdout", "--grant", "argv")
	run := func(t *testing.T, args ...string) string {
		t.Helper()
		out, stderr := env.invoke(t, exe, "", 0, args...)
		if stderr != "" {
			t.Fatal(stderr)
		}
		return strings.TrimSpace(out)
	}
	for _, tc := range []struct {
		mode, method, elements, text, field, value string
	}{
		{"acl", "ACL", "acl ace principal href grant privilege read privilege {urn:x}review", "/people/alice", "", ""},
		{"empty", "ACL", "acl", "", "", ""},
		{"label", "LABEL", "label set label-name", "R&D 1", "Depth", "1"},
		{"preview", "REPORT", "merge-preview source href", "/source", "Depth", ""},
		{"merge", "MERGE", "merge source href href no-auto-merge", "/a/b", "", ""},
		{"order", "ORDERPATCH", "orderpatch ordering-type href order-member segment position after segment", "DAV:customrelease%201a", "", ""},
		{"position", "PUT", "", "data", "Position", "after a"},
		{"sync", "REPORT", "sync-collection sync-token sync-level limit nresults prop {urn:x}rating", "urn:cursor:111", "Prefer", "return=minimal"},
	} {
		t.Run(tc.mode, func(t *testing.T) {
			raw, err := hex.DecodeString(run(t, tc.mode))
			if err != nil {
				t.Fatal(err)
			}
			reader := bufio.NewReader(bytes.NewReader(raw))
			r, err := http.ReadRequest(reader)
			if err != nil {
				t.Fatal(err)
			}
			defer r.Body.Close()
			if r.Host != "example.org" || r.RequestURI != "/docs/" || r.Method != tc.method {
				t.Fatalf("request %s %s %s", r.Host, r.Method, r.RequestURI)
			}
			if tc.field != "" && r.Header.Get(tc.field) != tc.value {
				t.Fatal(r.Header)
			}
			if tc.mode == "sync" && r.Header.Get("Depth") != "0" {
				t.Fatal(r.Header)
			}
			data, err := io.ReadAll(r.Body)
			if err != nil || int64(len(data)) != r.ContentLength || reader.Buffered() != 0 {
				t.Fatalf("length %d, %d, %v", len(data), r.ContentLength, err)
			}
			if tc.elements == "" {
				if string(data) != tc.text {
					t.Fatalf("bad payload %q", data)
				}
				return
			}
			if !strings.HasPrefix(r.Header.Get("Content-Type"), "application/xml") {
				t.Fatal(r.Header)
			}
			dec := xml.NewDecoder(bytes.NewReader(data))
			var names []string
			var content strings.Builder
			for {
				token, err := dec.Token()
				if err == io.EOF {
					break
				}
				if err != nil {
					t.Fatal(err)
				}
				switch n := token.(type) {
				case xml.StartElement:
					name := n.Name.Local
					if n.Name.Space != "DAV:" {
						name = "{" + n.Name.Space + "}" + name
					}
					names = append(names, name)
				case xml.CharData:
					content.Write(n)
				}
			}
			if strings.Join(names, " ") != tc.elements || content.String() != tc.text {
				t.Fatalf("unexpected XML %s", data)
			}
		})
	}
	for _, mode := range []string{"protected", "segment", "wrongdepth"} {
		t.Run(mode, func(t *testing.T) {
			if got := run(t, mode); got != "invalid" {
				t.Fatalf("accepted invalid request %s", got)
			}
		})
	}
	for _, tc := range []struct{ effect, want string }{
		{"grant", "allowed"}, {"deny", "denied"}, {"other", "invalid"},
	} {
		t.Run(tc.effect, func(t *testing.T) {
			s := "<z:acl xmlns:z='DAV:'>\n<z:ace><z:principal><z:authenticated/></z:principal><z:" + tc.effect + "><z:privilege><z:read/></z:privilege></z:" + tc.effect + "></z:ace>\n</z:acl>"
			if got := run(t, "inspect", hex.EncodeToString([]byte(s))); got != tc.want {
				t.Fatalf("got %q want %q", got, tc.want)
			}
		})
	}
}
