package app

import (
	"strings"
	"testing"
)

// The protocol and interchange examples use in-memory messages and files.
// Network behavior is covered separately by the corresponding loopback tests.
func TestProtocolGuides(t *testing.T) {
	env := installed(t)
	for _, guide := range []string{
		"network/local", "network/remote", "network/filesystems", "network/management",
		"network/coordination", "network/telephony", "network/iot", "messaging/chat", "messaging/rpc",
		"application/observability", "system/industrial", "directory/ldap",
		"formats/contacts", "media/formats", "media/streaming",
	} {
		t.Run(guide, func(t *testing.T) {
			blocks := guideListings(t, env.libraryGuide(guide+".md"))
			path := env.write(t, strings.Join(blocks, "\n\n"))
			for _, mode := range bothModes {
				env.test(t, path, len(blocks), mode...)
			}
		})
	}
}
