package codec

import (
	"bytes"
	"encoding/json"
)

// Require the declared field order, spelling and unique keys for this profile.
func Canonical(body []byte, to any) bool {
	if json.Unmarshal(body, to) != nil {
		return false
	}
	encoded, err := json.Marshal(to)
	return err == nil && bytes.Equal(body, encoded)
}
