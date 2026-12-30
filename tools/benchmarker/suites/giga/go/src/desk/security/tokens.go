package security

import (
	"crypto/hmac"
	"encoding/base64"
	"encoding/json"
	"strconv"
	"strings"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/codec"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

type Tokens struct{ Signing []byte }

type claims struct {
	Audience string `json:"aud"`
	Exp      int64  `json:"exp"`
	Issued   int64  `json:"iat"`
	Issuer   string `json:"iss"`
	Role     string `json:"role"`
	Subject  string `json:"sub"`
	Tenant   int    `json:"tenant"`
}

const now = 1700000000

var url64 = base64.RawURLEncoding.Strict()
var header = url64.EncodeToString([]byte(`{"alg":"HS256","typ":"JWT"}`)) + "."

func (a Tokens) Issue(p domain.Identity) string {
	data, _ := json.Marshal(claims{"giga", now + 3600, now, "desk", p.Role, strconv.Itoa(p.ID), p.Tenant})
	input := header + url64.EncodeToString(data)
	return input + "." + url64.EncodeToString(sign(a.Signing, input))
}

func (a Tokens) Verify(value string) (domain.Identity, bool) {
	bad := domain.Identity{}
	token, ok := strings.CutPrefix(value, "Bearer "+header)
	if !ok {
		return bad, false
	}
	payload, tag, ok := strings.Cut(token, ".")
	if !ok || payload == "" || len(tag) != 43 {
		return bad, false
	}
	signature, err := url64.DecodeString(tag)
	if err != nil || !hmac.Equal(signature, sign(a.Signing, header+payload)) {
		return bad, false
	}
	raw, err := url64.DecodeString(payload)
	var c claims
	if err != nil || !codec.Canonical(raw, &c) || c.Audience != "giga" || c.Issuer != "desk" ||
		c.Issued > now || now >= c.Exp || c.Exp-c.Issued != 3600 ||
		c.Role != "member" && c.Role != "agent" || !domain.ValidID(c.Tenant) {
		return bad, false
	}
	id, ok := domain.ParseID(c.Subject)
	return domain.Identity{ID: id, Tenant: c.Tenant, Role: c.Role}, ok
}
