package security

import (
	"crypto/hmac"
	"crypto/sha256"
	"encoding/hex"
)

func sign(key []byte, s string) []byte {
	h := hmac.New(sha256.New, key)
	h.Write([]byte(s))
	return h.Sum(nil)
}

func Matches(key []byte, credential, proof string) bool {
	actual := hex.EncodeToString(sign(key, credential))
	return hmac.Equal([]byte(actual), []byte(proof))
}
