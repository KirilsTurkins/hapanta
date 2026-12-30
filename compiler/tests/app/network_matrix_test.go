package app

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"sync/atomic"
	"testing"
)

func TestMatrixClient(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			var count atomic.Int32
			peer := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				w.Header().Set("Content-Type", "application/json")
				count.Add(1)
				t.Logf("%s %s", r.Method, r.RequestURI)
				auth := r.Header.Get("Authorization")
				if r.URL.Path == "/_matrix/client/v3/login" {
					if auth != "" {
						t.Error("unexpected authorization on login")
					}
				} else if auth != "Bearer fixture-token" {
					t.Error("missing access token")
				}
				switch r.Method + " " + r.RequestURI {
				case "POST /_matrix/client/v3/login":
					var login struct {
						Type       string
						Identifier struct{ User string }
						Password   string
					}
					if json.NewDecoder(r.Body).Decode(&login) != nil || login.Type != "m.login.password" || login.Identifier.User != "a" || login.Password != "p" {
						t.Error("malformed login")
					}
					io.WriteString(w, "{\"user_id\":\"@a:s\",\"access_token\":\"fixture-token\",\"device_id\":\"X\"}")
				case "GET /_matrix/client/v3/sync?timeout=200&since=a%2Bb%3D%3D":
					io.WriteString(w, "{\"next_batch\":\"s2\"}")
				case "POST /_matrix/client/v3/join/%23local%3Aexample.org":
					if body, e := io.ReadAll(io.LimitReader(r.Body, 4)); e != nil || string(body) != "{}" {
						t.Errorf("join payload %q (%v)", body, e)
					}
					io.WriteString(w, "{\"room_id\":\"!room:example.org\"}")
				case "PUT /_matrix/client/v3/rooms/%21room%3Aexample.org/send/m.room.message/txn-1":
					var text struct{ Body, Msgtype string }
					if json.NewDecoder(r.Body).Decode(&text) != nil || text.Body != "hello" || text.Msgtype != "m.text" {
						t.Error("message payload")
					}
					io.WriteString(w, "{\"event_id\":\"$a/b\"}")
				case "GET /_matrix/client/v3/rooms/%21room%3Aexample.org/event/%24a%2Fb":
					w.Header().Set("Retry-After", "3")
					w.WriteHeader(429)
					io.WriteString(w, "{\"errcode\":\"M_LIMIT_EXCEEDED\",\"error\":\"slow\",\"retry_after_ms\":500}")
				case "GET /_matrix/client/v3/account/whoami":
					io.WriteString(w, `{"user_id":"@élise:[2001:db8::1]:8448"}`)
				case "GET /_matrix/client/v3/joined_rooms":
					io.WriteString(w, `{"joined_rooms":["!opaque",67]}`)
				default:
					t.Errorf("unexpected Matrix endpoint %s %s", r.Method, r.RequestURI)
					w.WriteHeader(400)
				}
			}))
			peer.TLS = config.Clone()
			peer.StartTLS()
			defer peer.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "matrix.hap")
			flags := append([]string{"--grant", "argv", "--grant", "exchange=" + peer.URL + ";trust=" + root}, mode...)
			exe := i.build(t, src, "matrix", flags...)
			if out, err := i.invoke(t, exe, "", 0, peer.URL); out != "" || err != "" {
				t.Fatalf("out %q, err %q", out, err)
			}
			if got := count.Load(); got != 7 {
				t.Errorf("%d requests, want seven", got)
			}
		})
	}
}
