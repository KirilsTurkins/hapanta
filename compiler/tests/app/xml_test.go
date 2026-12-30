package app

import (
	"bytes"
	"encoding/hex"
	"encoding/xml"
	"fmt"
	"io"
	"path/filepath"
	"strings"
	"testing"
)

// Use the Go standard library as an independent reader for generated
// documents. Compare expanded names, value text, source intervals,
// attribute order and nested elements. A namespace binding is not
// an ordinary attribute. Adjacent literal and CDATA text may coalesce.
type xmlExpected struct {
	name        xml.Name
	attributes  []xml.Attr
	start, stop int64
	content     strings.Builder
	children    []*xmlExpected
}

func xmlHex(s string) string { return hex.EncodeToString([]byte(s)) }

func xmlExpanded(name xml.Name) string { return xmlHex(name.Space) + ":" + xmlHex(name.Local) }

func (e *xmlExpected) describe(out *strings.Builder) {
	fmt.Fprintf(out, "[%d,%d;%s", e.start, e.stop, xmlExpanded(e.name))
	for _, attr := range e.attributes {
		if attr.Name.Space == "xmlns" || (attr.Name.Space == "" && attr.Name.Local == "xmlns") {
			continue
		}
		fmt.Fprintf(out, ";%s=%s", xmlExpanded(attr.Name), xmlHex(attr.Value))
	}
	out.WriteString("#" + xmlHex(e.content.String()))
	for _, child := range e.children {
		child.describe(out)
	}
	out.WriteByte(']')
}

func xmlView(t *testing.T, data string) string {
	t.Helper()
	d := xml.NewDecoder(strings.NewReader(data))
	var stack []*xmlExpected
	var root *xmlExpected
	for {
		start := d.InputOffset()
		token, err := d.Token()
		if err == io.EOF {
			break
		}
		if err != nil {
			t.Fatalf("test XML %q: %v", data, err)
		}
		switch tok := token.(type) {
		case xml.StartElement:
			node := &xmlExpected{name: tok.Name, attributes: tok.Attr, start: start}
			if len(stack) > 0 {
				p := stack[len(stack)-1]
				p.children = append(p.children, node)
			} else {
				root = node
			}
			stack = append(stack, node)
		case xml.EndElement:
			stack[len(stack)-1].stop = d.InputOffset()
			stack = stack[:len(stack)-1]
		case xml.CharData:
			for _, node := range stack {
				node.content.Write(tok)
			}
		}
	}
	if root == nil || len(stack) != 0 {
		t.Fatal("invalid generated document")
	}
	var out strings.Builder
	root.describe(&out)
	return out.String()
}

func xmlEscape(t *testing.T, s string) string {
	t.Helper()
	var buf bytes.Buffer
	if err := xml.EscapeText(&buf, []byte(s)); err != nil {
		t.Fatal(err)
	}
	return buf.String()
}

const xmlRunner = `Hex word ← std.bytes.Hex std.text.Utf8 word
Id name ← (Hex name.uri) , ":" , Hex name.local
Attr field ← ";" , (Id field.name) , "=" , Hex field.value
View node ←
    p ← std.formats.xml.Position node
    pos ← (std.text.Show p.start) , "," , std.text.Show p.stop
    head ← "[" , pos , ";" , Id std.formats.xml.Name node
    fields ← std.formats.xml.Attributes node
    children ← std.formats.xml.Elements node
    Attrs _ ←
        0 = ≢ fields : ""
        "" std.text.Join Attr¨ fields
    Nested _ ←
        0 = ≢ children : ""
        "" std.text.Join View¨ children
    head , (Attrs ⟨⟩) , "#" , (Hex std.formats.xml.Text node) , (Nested ⟨⟩) , "]"

Evaluate line ←
    fields ← "|" std.text.Split line
    bytes ← (std.bytes.Unhex fields[1]).bytes
    result ← std.formats.xml.Parse bytes
    ("malformed" ⍙ result).exists : "!"
    ("limit" ⍙ result).exists : result.limit
    fields[0] ≡ "v" : View result.parsed
    fields[0] ≡ "x" : Hex std.formats.xml.Text result.parsed
    fields[0] ≡ "n" : std.text.Show ≢ result.parsed std.formats.xml.Descendants "n"
    "ok"
`

func testXMLDocuments(t *testing.T) {
	var m jsonMessages
	for _, data := range []string{
		"<r/>", "<r></r>", "  <r a='b' />\r\n", "<a>x\r\ny\rz</a>",
		"<v><![CDATA[]]><![CDATA[a<>&]]>z</v>", "<a>q<!-- x -->w<?foo?>e</a>",
		`<doc a='a&amp;b' b="a>&lt;" c='&quot;&apos;'/>`,
		`<r xmlns="urn:x"><r xmlns=""><a/></r><p:r xmlns:p="urn:y"/></r>`,
		`<a xmlns:x="urn:x" xmlns:y="urn:y" x:k="1" y:k="2" k="3" xml:lang="de"/>`,
		`<?xml version="1.0" standalone="yes"?><?app ok?><root/><!--tail-->`,
		`<?xml version = '1.0' encoding='utf-8' standalone="no" ?><λ><北/></λ>`,
		`<r>10 &lt; 12 &#x26; &#38; &amp;lt; &#0000083; &#x0001F680;</r>`,
	} {
		m.add("v", data, xmlView(t, data))
	}
	for n := 0; n < 64; n++ {
		phrase := xmlEscape(t, fmt.Sprintf("λ %d/🪐 '\"&\t<>", n))
		var doc strings.Builder
		if n%2 == 0 {
			doc.WriteString("<?xml version=\"1.0\"?>\r\n")
		}
		fmt.Fprintf(&doc, `<d:book title="%s" xmlns:d="urn:d" xmlns="urn:shop">`, phrase)
		for k := 0; k < n%6; k++ {
			fmt.Fprintf(&doc, `<i key='%d' d:name="%s">text%d<![CDATA[<a&b>]]><!--test-->`, k, phrase, k)
			if k%2 == 0 {
				fmt.Fprintf(&doc, `<d:tag xmlns:d="urn:%d">%s</d:tag>`, k, phrase)
			} else {
				doc.WriteString(`<t xmlns=""><c/></t>`)
			}
			doc.WriteString("<?ok yes?></i>\r\n")
		}
		doc.WriteString("</d:book>")
		m.add("v", doc.String(), xmlView(t, doc.String()))
	}
	// Repeated lexical tags must keep their own parent, name context and
	// byte interval. Vary siblings, depth and how often the scope changes.
	for _, n := range []int{1, 5, 6, 7, 8, 11, 12, 21, 22, 23, 24, 31, 32, 63, 64, 129} {
		var mixed strings.Builder
		mixed.WriteString("<?xml version='1.0'?>\n<!--before--><r xmlns='urn:data' xmlns:p='urn:fields'>")
		for i := 0; i < n; i++ {
			mixed.WriteString("<p:g id='001'><a>same</a><p:g id='001'/><a>")
			fmt.Fprintf(&mixed, "%d", i%4)
			mixed.WriteString("</a ><!--ok--><![CDATA[a]]><?x?></p:g>\r\n")
		}
		mixed.WriteString("</r> \n<!--after-->")
		flat := "<r>" + strings.Repeat("<a/>", n) + "</r>"
		nested := "<a>" + strings.Repeat("<a attr='1'>", n%120) + "OK" + strings.Repeat("</a>", n%120) + "</a>"
		scopes := "<r xmlns='urn:t'>" + strings.Repeat("<v/><g xmlns='urn:q'><v/></g>", n) + "<v/></r>"
		for _, data := range []string{flat, nested, mixed.String(), scopes} {
			m.add("v", data, xmlView(t, data))
		}
	}
	nValid := len(m.inputs)
	m.invalid("b",
		"", " ", "plain", "<", "</r>", "<a><b></a></b>", "<root>", "<a></b>", "<a><b/></c>",
		"<>", "</>", "<></>", "</><a/>", "< />", "< a/>", "< a></ a>", "<a></ a>",
		"<a/ ></a>", "<a></a/>", "<a></a x='b'>", "<a =''/>", "<a a='1' ='xyz'/>",
		"<??><a/>", "<? ? ><a/>", "<? ?><a/>", "<?xml?><a/>", "<a x='ok'junk/>",
		"<a/><!---->x", "<a><??></a>", "<a><!></a>", "<a><!--></a>", "<a><![]]></a>",
		"<a><b></b><!--foo--bar--></a>", "<a v='&#13'/>", "<a x=\"a\"x=\"a\"/>",
		"<?xml version='1.0' encoding='UTF\r8'?><r/>", "<?xml version='1.0' encoding='utf\t8'?><r/>",
		"<?xml version='1.0' encoding='UTF-&#56;'?><r/>", "<?xml version='1.0' encoding='utf 8'?><r/>",
		"<?xml version=\"1.0\"encoding=\"UTF-8\"?><r/>", "<?xml version='1.0'?><?xml version='1.0'?><r/>",
		"<r xmlns:p='u' xmlns:p='v'/>", "<r xmlns='u' xmlns='u'/>", "<r xmlns='urn:y z'/>",
		"<r xmlns:p='http://www.w3.org/XML/1998/namespace'/>", "<a><r/>&#x-1;</a>",
		"<r>invalid\x00</r>", "<a\x01/>", "<a\x08/>", "<a>\xe0\xa0</a>",
		"<a/> <b/>", "<a/>x", "<!---->", "<a/><?xml version='1.0'?>", "<r/ >",
		"<a k/>", "<a k=abc/>", "<a k='a'b='b'/>", "<a k = 'x' k='x'/>", "<a k='<'/>",
		"<r><?xml?></r>", "<?XML version='1.0'?><r/>", "<?bad:name?><r/>",
		"<?xml?><r/>", " <?xml version='1.0'?><r/>", "<?xml version='1.1'?><r/>",
		"<?xml encoding='UTF-8'?><r/>", "<?xml version='1.0' standalone='maybe'?><r/>",
		"<?xml version='1.0' encoding='UTF-16'?><r/>", "<?xml version='1.0' extra='v'?><r/>",
		"<?xml version='1.0' version='1.0'?><r/>", "<?xml version='1.0' standalone='yes' encoding='UTF-8'?><r/>",
		"<!DOCTYPE r><r/>", "<!DOCTYPE r SYSTEM 'urn:none'><r/>", "<!ENTITY name 'x'><r/>",
		"<r>&other;</r>", "<r>a&b</r>", "<r>&amp</r>", "<r>&#;</r>", "<r>&#x;</r>", "<r>&#X20;</r>",
		"<r>&#0;</r>", "<r>&#xD800;</r>", "<r>&#1114112;</r>", "<r>&#65535;</r>",
		"<r>&#xFFFE;</r>", "<r>&#99999999999999999999999;</r>", "<r a='&bad;'/>",
		"<a>]]></a>", "<a><!--bad--word--></a>", "<a><!--bad---></a>", "<a><!--</a>",
		"<a><![BAD[x]]></a>", "<a><![CDATA[</a>", "<![CDATA[x]]><a/>", "<1a/>", "<:a/>", "<a:/>",
		"<a:b:c/>", "<.x/>", "<a b:='c'/>", "<x:root/>", "<root y:k='v'/>", "<xmlns:root/>",
		"<a xmlns:x=''/>", "<a xmlns:xmlns='urn:x'/>", "<a xmlns:xml='urn:z'/>",
		"<r xmlns='http://www.w3.org/XML/1998/namespace'/>",
		"<r xmlns:p='http://www.w3.org/2000/xmlns/'/>",
		"<r xmlns:p='urn:t' xmlns:q='urn:t' p:x='a' q:x='b'/>",
		"<r><c xmlns:p='urn:only'/><p:other/></r>",
		"<a>\ufffe</a>", "<a>\uffff</a>", "<a>\xed\xa0\x80</a>", "<a>\xf0\x9f</a>")
	common := "<r>" + strings.Repeat("<a><b>ok</b></a>", 14)
	for _, invalid := range []string{
		"<a><b>ok</z></a>", "<a><b>ok</b></w>", "<a><b>ok</b></a/>", "<?xml version='1.0'?>",
		"<p:c/>", "<a bad='&unknown;'/>", "<a><b>ok</b>&bad;</a>", "<![]]>",
	} {
		m.invalid("b", common+invalid+"</r>")
	}
	nBad := len(m.inputs) - nValid
	for b := 0; b < 256; b++ {
		raw := "<r>" + string([]byte{byte(b)}) + "</r>"
		ok := b == 9 || b == 10 || b == 13 || (b >= 32 && b < 128 && b != '<' && b != '&')
		if ok {
			m.add("v", raw, xmlView(t, raw))
		} else {
			m.invalid("b", raw)
		}
	}
	for _, n := range []int{1, 2, 7, 32, 63, 64, 127} {
		m.add("n", strings.Repeat("<n>", n)+strings.Repeat("</n>", n), fmt.Sprint(n-1))
		m.add("n", "<r>"+strings.Repeat("<n/>", n)+"</r>", fmt.Sprint(n))
	}
	m.add("b", strings.Repeat("<n>", 129)+strings.Repeat("</n>", 129), "depth")
	m.add("x", "<a>&#x"+strings.Repeat("0", 500)+"1F680;</a>", xmlHex("🚀"))
	m.add("x", "<a>"+strings.Repeat("&amp;lt;", 512)+"</a>", xmlHex(strings.Repeat("&lt;", 512)))
	m.add("x", "<a>"+strings.Repeat("λ", 8192)+"</a>", xmlHex(strings.Repeat("λ", 8192)))
	checkLineApplication(t, xmlRunner, m.inputs, m.expected)
	t.Logf("%d XML cases including %d structured comparisons, %d invalid documents and all single bytes", len(m.inputs), nValid, nBad)
}

// Read the actual byte streams with a second implementation. An encoder
// and its matching decoder could share a bug in whitespace or escaping.
func testXMLWriters(t *testing.T) {
	const code = `Raw s ←
    attrs ← ⟨name: "d:note", value: s⟩‿⟨name: "xmlns:d", value: "urn:data"⟩
    a ← std.formats.xml.Chars s
    b ← std.formats.xml.CData s
    c ← "d:unit" std.formats.xml.Element s
    std.formats.xml.Write "d:entry" std.formats.xml.Element ⟨attributes: attrs, children: a‿b‿c⟩
Typed s ←
    doc ← ⟨local: "entry", uri: "urn:data", item: "unit"⟩
    doc std.formats.xml.Encode ⟨id: 18446744073709551615u64, label: s, items: s‿s⟩
⎕ Each lines ←
    ⟨item: line⟩ ↞ ⎕ lines std.task.stream.Next ⟨⟩
    ⟨decoded: word⟩ ↞ std.text.FromUtf8 (std.bytes.Unhex line.text).bytes
    _ ← ⎕ std.io.console.Print std.bytes.Hex Raw word
    _ ← ⎕ std.io.console.Print std.bytes.Hex Typed word
    ⎕ Each lines
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "labels", run: Each⟩
    reply ≡ ⟨end: ⟨⟩⟩ : 0
    1
`
	words := []string{"", "007", "λ北🪐", "]]>", "]]]>\r]]>", "\r\n\t\r", "'\"<&>", "&amp;lt; &#10; &#x1F680;", "</entry><other/>"}
	for i := 0; i < 32; i++ {
		words = append(words, strings.Repeat("x", i)+"<&]]> \r\r\n🪐\t'\""+strings.Repeat("]", i%5))
	}
	var lines []string
	for _, word := range words {
		lines = append(lines, xmlHex(word))
	}
	env := installed(t)
	src := env.write(t, code)
	save(t, filepath.Join(env.work, "labels"), strings.Join(lines, "\n")+"\n")
	for _, mode := range bothModes {
		app := env.build(t, src, "emit"+strings.Join(mode, ""), append(mode, "--grant", "files=read:"+env.work)...)
		out, err := env.invoke(t, app, "", 0)
		docs := strings.Fields(out)
		if len(docs) != 2*len(words) || err != "" {
			t.Fatalf("got %d XML documents and stderr %q", len(docs), err)
		}
		parse := func(i int, into any) {
			t.Helper()
			raw, err := hex.DecodeString(docs[i])
			if err != nil {
				t.Fatal(err)
			}
			if err := xml.Unmarshal(raw, into); err != nil {
				t.Fatalf("document %d %q: %v", i, raw, err)
			}
		}
		for i, word := range words {
			var entry struct {
				XMLName xml.Name `xml:"urn:data entry"`
				Note    string   `xml:"urn:data note,attr"`
				Data    string   `xml:",chardata"`
				Units   []string `xml:"urn:data unit"`
			}
			parse(i*2, &entry)
			if entry.Note != word || entry.Data != word+word || len(entry.Units) != 1 || entry.Units[0] != word {
				t.Fatalf("fragment %q became %+v", word, entry)
			}
			var bound struct {
				XMLName xml.Name `xml:"urn:data entry"`
				ID      uint64   `xml:"urn:data id"`
				Label   string   `xml:"urn:data label"`
				Items   struct {
					Units []string `xml:"urn:data unit"`
				} `xml:"urn:data items"`
			}
			parse(i*2+1, &bound)
			items := bound.Items.Units
			if bound.ID != ^uint64(0) || bound.Label != word || len(items) != 2 || items[0] != word || items[1] != word {
				t.Fatalf("typed %q became %+v", word, bound)
			}
		}
	}
	t.Logf("%d constructed and typed documents per mode", 2*len(words))
}

func testXMLContracts(t *testing.T) {
	const runner = `limits ← ⟨bytes: 32, depth: 2, attributes: 0, nodes: 2⟩
Bad "name" ← "bad name" std.formats.xml.Element "word"
Bad "name-empty" ← "" std.formats.xml.Element ⟨⟩
Bad "chars" ← std.formats.xml.Chars text ⊥ [1u32]
Bad "comment" ← std.formats.xml.Comment "a--b"
Bad "last" ← std.formats.xml.Comment "a-"
Bad "instruction" ← std.formats.xml.Instruction ⟨target: "view", data: "one?>two"⟩
Bad "target" ← std.formats.xml.Instruction ⟨target: "XmL", data: ""⟩
Bad "prefix" ← std.formats.xml.Write "p:r" std.formats.xml.Element "unbound"
Bad "duplicate" ←
    attr ← ⟨name: "key", value: "1"⟩
    std.formats.xml.Write "r" std.formats.xml.Element ⟨attributes: attr‿attr⟩
Bad "fragment" ← std.formats.xml.Write std.formats.xml.Chars "<root/>"
Bad "negative" ← std.formats.xml.ParseWithin ⟨bytes: b"<a/>", limits: limits ∪ ⟨bytes: ¯1⟩⟩
Bad "typo" ← std.formats.xml.ParseWithin ⟨bytes: b"<a/>", limits: limits ∪ ⟨node: 0⟩⟩
Bad "options" ← text std.formats.xml.Decode ⟨root: "a", bytes: b"<a/>", limits: limits⟩
Bad "item" ← ⟨local: "r", item: "p:item"⟩ std.formats.xml.Encode [1]
Bad "axis" ← std.formats.xml.Parse (b"<r/>")@[byte]
⎕ Main _ ⇐
    key ← ⎕ std.io.console.ReadLine ⟨⟩
    _ ← Bad key
    0
`
	env := installed(t)
	src := env.write(t, runner)
	for _, opts := range bothModes {
		app := env.build(t, src, "xml-contracts"+strings.Join(opts, ""), opts...)
		for _, c := range []struct{ key, why string }{
			{"name", "invalid XML name"},
			{"name-empty", "invalid XML name"},
			{"chars", "invalid XML character"},
			{"comment", "invalid XML comment"},
			{"last", "invalid XML comment"},
			{"instruction", "invalid XML instruction"},
			{"target", "reserved XML instruction target"},
			{"prefix", "invalid XML tree"},
			{"duplicate", "invalid XML tree"},
			{"fragment", "expected XML document element"},
			{"negative", "negative XML limit"},
			{"typo", "unknown XML limit"},
			{"options", "expected XML bytes and root"},
			{"item", "invalid XML local name"},
			{"axis", "expected positional XML bytes"},
		} {
			env.fails(t, app, c.key+"\n", c.why)
		}
	}
}

func testXMLGuide(t *testing.T) {
	env := installed(t)
	page := filepath.Join(env.root, "docs", "guides", "xml.md")
	src := env.write(t, guideProgram(t, page, "supplier ←"))
	markdown := strings.ReplaceAll(string(read(t, page)), "\r\n", "\n")
	parts := strings.Split(markdown, "```xml\n")
	if len(parts) != 3 {
		t.Fatal("expected a delivery and a receipt")
	}
	sample, _, _ := strings.Cut(parts[1], "```")
	receipt, _, _ := strings.Cut(parts[2], "\n```")
	replace := func(from, to string) string { return strings.ReplaceAll(sample, from, to) }
	renamed := strings.NewReplacer("xmlns:d", "xmlns:w", "d:", "w:").Replace(sample)
	secret := replace("007 &amp; B", "private-42")
	const fileError = "Cannot read delivery.xml within 64 KiB"
	const dataError = "Check the delivery document"
	for _, mode := range bothModes {
		env.test(t, src, 2, mode...)
		name := "receive" + strings.Join(mode, "")
		tree := directory(t, env.work, name)
		app := env.build(t, src, name, append(mode, "--grant", "files=read:"+tree)...)
		for i, c := range []struct{ file, result, diagnostic string }{
			{"", "", fileError}, // Missing file.
			{sample, receipt, ""},
			{"\ufeff" + strings.ReplaceAll(renamed, "\n", "\r\n"), receipt, ""},
			{replace("007", "🪐"), strings.ReplaceAll(receipt, "007", "🪐"), ""},
			{replace("<d:details>", "<d:note>ok</d:note><d:details>"), receipt, ""},
			{strings.Repeat(" ", 65537), "", fileError},
			{secret + "<extra/>", "", dataError},
			{replace("urn:stock", "urn:other"), "", dataError},
			{replace(" id=", " d:id="), "", dataError},
			{replace("007 &amp; B", ""), "", dataError},
			{replace("12", "-1"), "", dataError},
			{replace("12", "4294967296"), "", dataError},
			{replace("2026-03-01", "2026-02-29"), "", dataError},
			{replace("</d:details>", "<d:note>private</d:note></d:details>"), "", dataError},
			{replace("</d:details>", "</d:details><d:details/>"), "", dataError},
			{replace("<d:details>", strings.Repeat("<d:note/>", 100)+"<d:details>"), "", dataError},
		} {
			if i != 0 {
				save(t, filepath.Join(tree, "delivery.xml"), c.file)
			}
			exit := 0
			if c.diagnostic != "" {
				exit = 2
			}
			out, err := env.invoke(t, app, "", exit)
			if strings.TrimSpace(out) != c.result || strings.TrimSpace(err) != c.diagnostic {
				t.Fatalf("delivery %d got %q stderr %q, want %q stderr %q", i, out, err, c.result, c.diagnostic)
			}
		}
	}
}
