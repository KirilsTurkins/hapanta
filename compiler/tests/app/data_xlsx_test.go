package app

import (
	"archive/zip"
	"bytes"
	"encoding/xml"
	"io"
	"strings"
	"testing"
)

// Use non-consecutive IDs and different part names, including a worksheet
// outside the workbook directory. Ignore the oversized dimension hint.
func xlsxArchive(t *testing.T, edits ...string) []byte {
	t.Helper()
	const rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
	const main = "http://schemas.openxmlformats.org/spreadsheetml/2006/main"
	const links = `<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">`
	const end = "</Relationships>"
	parts := []struct{ name, data string }{
		{"_rels/.rels", links + `<Relationship Id="root" Type="` + rel + `/officeDocument" Target="main/book.xml"/>` + end},
		{"main/book.xml", `<workbook xmlns="` + main + `" xmlns:r="` + rel + `">
          <workbookPr date1904="true"/><sheets>
            <sheet name="intro" sheetId="9" r:id="later"/><sheet name="Data" sheetId="12" r:id="chosen"/>
          </sheets></workbook>`},
		{"main/_rels/book.xml.rels", links + `
          <Relationship Id="chosen" Type="` + rel + `/worksheet" Target="../reports/sales.xml"/>
          <Relationship Id="later" Type="` + rel + `/worksheet" Target="front.xml"/>
          <Relationship Id="styles" Type="` + rel + `/styles" Target="/support/look.xml"/>
          <Relationship Id="table" Type="` + rel + `/sharedStrings" Target="./strings.xml"/>` + end},
		{"main/front.xml", `<worksheet xmlns="` + main + `"><sheetData/></worksheet>`},
		{"reports/sales.xml", `<worksheet xmlns="` + main + `"><dimension ref="A1:XFD1048576"/><sheetData>
          <row r="4"><c r="AB4" t="s"><v>1</v></c><c r="AD4" s="2"><v>0</v></c></row>
          <row><c r="AB5"><f>1+2</f><v>3</v></c><c s="3"><v>0.5</v></c><c s="1"><v>1.5</v></c></row>
          <row r="1048576"><c r="XFD1048576"><v>7</v></c></row>
        </sheetData></worksheet>`},
		{"support/look.xml", `<styleSheet xmlns="` + main + `"><numFmts count="2">
          <numFmt numFmtId="234" formatCode="[Red]dd/mm/yyyy"/><numFmt numFmtId="165" formatCode="[h]:mm:ss"/>
          </numFmts><cellXfs count="4"><xf/><xf numFmtId="165"/><xf numFmtId="234"/><xf numFmtId="21"/></cellXfs></styleSheet>`},
		{"main/strings.xml", `<sst xmlns="` + main + `"><si><t>ignored</t></si>
          <si><r><t xml:space="preserve">Rich </t></r><r><t>_xD83D__xDE42_</t></r><rPh sb="0" eb="1"><t>unused</t></rPh></si></sst>`},
	}
	var buf bytes.Buffer
	w := zip.NewWriter(&buf)
	changed := make([]bool, len(edits)/2)
	for _, part := range parts {
		body := part.data
		for i := range changed {
			replaced := strings.ReplaceAll(body, edits[2*i], edits[2*i+1])
			changed[i] = changed[i] || body != replaced
			body = replaced
		}
		f, err := w.Create(part.name)
		if err != nil {
			t.Fatal(err)
		}
		if _, err := io.WriteString(f, body); err != nil {
			t.Fatal(err)
		}
	}
	for i, hit := range changed {
		if !hit {
			t.Fatalf("missing test marker %q", edits[i*2])
		}
	}
	if err := w.Close(); err != nil {
		t.Fatal(err)
	}
	return buf.Bytes()
}

func checkXLSX(t *testing.T, data []byte, check func(string, []byte, bool)) {
	t.Helper()
	z, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
	if err != nil {
		t.Fatal(err)
	}
	parts := map[string]string{}
	for _, f := range z.File {
		stream, err := f.Open()
		if err != nil {
			t.Fatal(err)
		}
		b, err := io.ReadAll(stream)
		if closeErr := stream.Close(); err != nil || closeErr != nil {
			t.Fatal(err, closeErr)
		}
		var node struct{ XMLName xml.Name }
		if err := xml.Unmarshal(b, &node); err != nil {
			t.Fatal(f.Name, err)
		}
		parts[f.Name] = string(b)
	}
	for path, tokens := range map[string][]string{
		"xl/workbook.xml":            {`name="Sales"`},
		"xl/worksheets/sheet1.xml":   {`topLeftCell="A2"`, `<c r="B1" t="s"><v>0</v></c>`, `<f>1&lt;2</f><v>1</v>`},
		"xl/sharedStrings.xml":       {`count="2" uniqueCount="1"`, `x&amp;y`},
		"xl/styles.xml":              {`<fgColor rgb="FFFF8822"/>`, `<b/>`},
		"xl/_rels/workbook.xml.rels": {`Target="sharedStrings.xml"`},
		"[Content_Types].xml":        {`PartName="/xl/sharedStrings.xml"`},
	} {
		for _, token := range tokens {
			if !strings.Contains(parts[path], token) {
				t.Fatalf("%s lacks %q", path, token)
			}
		}
	}
	valid := xlsxArchive(t)
	check("sheet1904", valid, true)
	check("limitsheet", valid, true)
	check("sheet1904", xlsxArchive(t, `Target="../reports/sales.xml"`, `Target="/reports/sales.xml"`), true)
	check("sheet1904", xlsxArchive(t,
		"http://schemas.openxmlformats.org/spreadsheetml/2006/main", "http://purl.oclc.org/ooxml/spreadsheetml/main",
		"http://schemas.openxmlformats.org/officeDocument/2006/relationships", "http://purl.oclc.org/ooxml/officeDocument/relationships"), true)
	first := func(serial string) []byte {
		return xlsxArchive(t, `date1904="true"`, `date1904="false"`, "<v>0</v>", "<v>"+serial+"</v>")
	}
	check("sheet1900", first("61"), true)
	check("badsheet", first("60"), true)
	for _, edit := range [][2]string{
		{`Target="../reports/sales.xml"`, `TargetMode="External" Target="../reports/sales.xml"`},
		{"../reports/sales.xml", "../../reports/sales.xml"},
		{`Id="later"`, `Id="chosen"`},
		{`r="AD4"`, `r="AB4"`},
		{`r="AB5"`, `r="AB6"`},
		{`r="XFD1048576"`, `r="XFE1048576"`},
		{"_xD83D__xDE42_", "_xD83D_"},
		{`t="s"><v>1`, `t="s"><v>2`},
		{`s="2"`, `s="7"`},
		{`<f>1+2`, `<f t="shared">1+2`},
	} {
		check("badsheet", xlsxArchive(t, edit[0], edit[1]), true)
	}
}
