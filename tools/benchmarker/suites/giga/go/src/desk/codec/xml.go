package codec

import (
	"bytes"
	"encoding/xml"
)

// The protocol permits a single, attribute-free envelope. Re-encoding
// also checks field order and rejects unknown fields and extra markup.
func XML(root string, value any) ([]byte, error) {
	var b bytes.Buffer
	enc := xml.NewEncoder(&b)
	err := enc.EncodeElement(value, xml.StartElement{Name: xml.Name{Local: root}})
	return b.Bytes(), err
}

func CanonicalXML(body []byte, to any) bool {
	if xml.Unmarshal(body, to) != nil {
		return false
	}
	expected, err := XML("request", to)
	return err == nil && bytes.Equal(body, expected)
}
