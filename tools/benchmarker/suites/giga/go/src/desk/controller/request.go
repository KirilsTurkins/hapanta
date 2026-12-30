package controller

import (
	"regexp"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/codec"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

const (
	jsonType = "application/json"
	xmlType  = "application/xml"
)

// Both controllers choose a decoder after route and access checks. Each
// command or filter then applies its domain rules to either representation.
func decode(media string, body []byte, form interface{ Valid() bool }) error {
	var canonical bool
	switch media {
	case jsonType:
		canonical = codec.Canonical(body, form)
	case xmlType:
		canonical = codec.CanonicalXML(body, form)
	default:
		return domain.Media
	}
	if !canonical || !form.Valid() {
		return domain.Invalid
	}
	return nil
}

type loginForm struct {
	ID  int    `json:"id" xml:"id"`
	Key string `json:"key" xml:"key"`
}

var keyPattern = regexp.MustCompile(`^[0-9a-f]{64}$`)

func (f loginForm) Valid() bool {
	return domain.ValidID(f.ID) && keyPattern.MatchString(f.Key)
}
