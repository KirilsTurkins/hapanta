package controller

import (
	"io"
	"net/http"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

type route struct {
	action, method, role string
	id                   int
}

func (c TicketController) Routes() http.Handler {
	mux := http.NewServeMux()
	bind := func(path string, target route) {
		mux.HandleFunc(path, func(w http.ResponseWriter, req *http.Request) {
			if req.Proto != "HTTP/1.1" || req.Host != "desk.test" || req.ContentLength < 0 || req.ContentLength > 4096 {
				panic(http.ErrAbortHandler)
			}
			body, err := io.ReadAll(http.MaxBytesReader(w, req.Body, 4096))
			if err != nil {
				panic(http.ErrAbortHandler)
			}
			media := req.Header.Get("Accept")
			switch media {
			case "", "*/*":
				media = jsonType
			case jsonType, xmlType:
			default:
				reject(domain.Unacceptable).write(w, jsonType)
				return
			}
			r := target
			if number := req.PathValue("id"); number != "" {
				var ok bool
				if r.id, ok = domain.ParseID(number); !ok {
					reject(domain.Missing).write(w, media)
					return
				}
			}
			if r.action == "watch" || r.action == "match" {
				watches := req.Context().Value(watchKey{}).(*WatchController)
				watches.handle(r, req, body).write(w, media)
				return
			}
			c.handle(r, req.Method, req.Header.Get("Authorization"), req.Header.Get("Content-Type"), body).write(w, media)
		})
	}
	bind("/v1/session", route{"session", "POST", "", 0})
	bind("/v1/summary", route{"summary", "GET", "agent", 0})
	bind("/v1/tickets", route{"create", "POST", "member", 0})
	bind("/v1/tickets/{id}", route{"read", "GET", "", 0})
	bind("/v1/tickets/{id}/claim", route{"claim", "POST", "agent", 0})
	bind("/v1/tickets/{id}/resolve", route{"resolve", "POST", "agent", 0})
	bind("/v1/tickets/{id}/reopen", route{"reopen", "POST", "member", 0})
	bind("/v1/watches/match", route{action: "match"})
	bind("/v1/watches/{id}", route{action: "watch"})
	bind("/", route{})
	return mux
}
