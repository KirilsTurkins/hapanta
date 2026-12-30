package app

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
)

func TestJMAPInterop(t *testing.T) {
	i := installed(t)
	config, trust := protocolTLS(t, i.work)
	const session = `{
  "capabilities": {
    "urn:ietf:params:jmap:core": {
      "maxSizeUpload": 10,
      "maxConcurrentUpload": 2,
      "maxSizeRequest": 2048,
      "maxConcurrentRequests": 2,
      "maxCallsInRequest": 2,
      "maxObjectsInGet": 2,
      "maxObjectsInSet": 4,
      "collationAlgorithms": []
    },
    "urn:ietf:params:jmap:mail": {},
    "urn:ietf:params:jmap:principals": {}
  },
  "accounts": {
    "a": {
      "name": "Me",
      "isPersonal": true,
      "isReadOnly": false,
      "accountCapabilities": {
        "urn:ietf:params:jmap:mail": {},
        "urn:ietf:params:jmap:principals:owner": {
          "accountIdForPrincipal": "d",
          "principalId": "p"
        }
      }
    },
    "d": {
      "name": "Directory",
      "isPersonal": false,
      "isReadOnly": true,
      "accountCapabilities": {
        "urn:ietf:params:jmap:principals": {
          "currentUserPrincipalId": "p"
        }
      }
    }
  },
  "primaryAccounts": {
    "urn:ietf:params:jmap:mail": "a"
  },
  "username": "u",
  "state": "s1",
  "apiUrl": "https://j.test/api",
  "uploadUrl": "https://j.test/u/{accountId}",
  "downloadUrl": "https://j.test/d/{accountId}/{blobId}/{name}?type={type}",
  "eventSourceUrl": "https://j.test/e?types={types}&closeafter={closeafter}&ping={ping}"
}`
	endpoint := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Header.Get("Authorization") != "Bearer local-test" || len(r.Header.Values("Authorization")) != 1 {
			t.Error("expected one bearer token")
			w.WriteHeader(401)
			return
		}
		w.Header().Set("Content-Type", "application/json;charset=utf-8")
		switch r.Method + " " + r.URL.Path {
		case "GET /.well-known/jmap":
			io.WriteString(w, strings.ReplaceAll(session, "https://j.test", "https://"+r.Host))
		case "POST /api":
			var request struct {
				Using       []string
				MethodCalls [][]any
			}
			if err := json.NewDecoder(r.Body).Decode(&request); err != nil || len(request.MethodCalls) != 1 ||
				len(request.MethodCalls[0]) != 3 || request.MethodCalls[0][0] != "Mailbox/get" ||
				request.MethodCalls[0][2] != "c" || len(request.Using) != 2 || request.Using[1] != "urn:ietf:params:jmap:mail" ||
				r.Header.Get("Content-Type") != "application/json" {
				t.Error("invalid mail batch")
			}
			io.WriteString(w, `{"methodResponses":[["Mailbox/get",{"accountId":"a","list":[],"notFound":["m"],"state":"t"},"c"]],"sessionState":"s1"}`)
		case "POST /u/a":
			body, err := io.ReadAll(r.Body)
			if err != nil || string(body) != "Hi" || r.Header.Get("Content-Type") != "text/plain" {
				t.Error("invalid upload")
			}
			w.WriteHeader(201)
			io.WriteString(w, `{"accountId":"a","blobId":"b","type":"text/plain","size":2}`)
		case "GET /d/a/b/test file":
			if r.URL.Query().Get("type") != "text/plain" {
				t.Error("missing download type")
			}
			w.Header().Set("Content-Type", "text/plain")
			io.WriteString(w, "Hi")
		case "GET /redirect":
			w.Header().Set("Location", "/unexpected")
			w.WriteHeader(307)
		case "GET /problem":
			w.Header().Set("Content-Type", "application/problem+json")
			w.WriteHeader(400)
			io.WriteString(w, `{"type":"urn:ietf:params:jmap:error:limit","limit":"maxCallsInRequest"}`)
		case "GET /plain":
			w.Header().Set("Content-Type", "text/plain")
			io.WriteString(w, "{}")
		default:
			t.Errorf("unexpected request %s %s", r.Method, r.URL.Path)
			w.WriteHeader(404)
		}
	}))
	endpoint.TLS = config
	endpoint.StartTLS()
	defer endpoint.Close()
	for n, mode := range bothModes {
		args := append([]string{"--grant", "argv", "--grant", "exchange=" + endpoint.URL + ";trust=" + trust}, mode...)
		exe := i.build(t, "library/tests/fixtures/messaging/jmap.hap", fmt.Sprintf("jmap%d", n), args...)
		out, stderr := i.invoke(t, exe, "", 0, endpoint.URL)
		if out != "" || stderr != "" {
			t.Fatalf("unexpected client output %q %q", out, stderr)
		}
	}
}
