package controller

import (
	"context"
	"net"
	"net/http"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain/watches"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/security"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/service"
)

type watchKey struct{}

type WatchController struct {
	tokens security.Tokens
	rules  service.Subscriptions
}

// Attach a fresh controller to the connection, outside the per-request path.
func WatchContext(tokens security.Tokens, limit int) func(context.Context, net.Conn) context.Context {
	return func(ctx context.Context, _ net.Conn) context.Context {
		return context.WithValue(ctx, watchKey{}, &WatchController{tokens: tokens, rules: service.NewSubscriptions(limit)})
	}
}

func (c *WatchController) handle(r route, req *http.Request, body []byte) response {
	match := r.action == "match"
	if match && req.Method != "POST" || !match && req.Method != "PUT" && req.Method != "GET" && req.Method != "DELETE" {
		return reject(domain.Method)
	}
	user, ok := c.tokens.Verify(req.Header.Get("Authorization"))
	if !ok {
		return reject(domain.Denied)
	}
	if user.Role != "agent" {
		return reject(domain.Forbidden)
	}
	if req.Method == "GET" || req.Method == "DELETE" {
		w, err := c.rules.Fetch(user, r.id, req.Method == "DELETE")
		return reply(http.StatusOK, w, err)
	}
	var f watches.Filter
	if err := decode(req.Header.Get("Content-Type"), body, &f); err != nil {
		return reject(err)
	}
	if match {
		return response{http.StatusOK, matches{c.rules.Match(user, f)}}
	}
	w, created, err := c.rules.Put(user, r.id, f)
	status := http.StatusOK
	if created {
		status = http.StatusCreated
	}
	return reply(status, w, err)
}
