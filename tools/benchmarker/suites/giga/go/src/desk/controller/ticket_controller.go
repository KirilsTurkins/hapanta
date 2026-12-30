package controller

import (
	"net/http"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain/tickets"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/service"
)

type TicketController struct {
	Sessions service.Sessions
	Workflow service.Workflow
}

func (c TicketController) handle(r route, method, authorization, media string, body []byte) response {
	if r.action == "" {
		return reject(domain.Missing)
	}
	if r.method != method {
		return reject(domain.Method)
	}
	var p domain.Identity
	if r.action != "session" {
		var ok bool
		p, ok = c.Sessions.Tokens.Verify(authorization)
		if !ok {
			return reject(domain.Denied)
		}
		if r.role != "" && p.Role != r.role {
			return reject(domain.Forbidden)
		}
	}
	switch r.action {
	case "session":
		var f loginForm
		if err := decode(media, body, &f); err != nil {
			return reject(err)
		}
		token, err := c.Sessions.Login(f.ID, f.Key)
		return reply(http.StatusOK, session{token}, err)
	case "summary":
		counts, err := c.Workflow.Summary(p)
		return reply(http.StatusOK, counts, err)
	case "read":
		t, err := c.Workflow.Read(p, r.id)
		return reply(http.StatusOK, t, err)
	case "create":
		var f tickets.Create
		if err := decode(media, body, &f); err != nil {
			return reject(err)
		}
		t, err := c.Workflow.Create(p, f)
		return reply(http.StatusCreated, t, err)
	default:
		var f tickets.Change
		if err := decode(media, body, &f); err != nil {
			return reject(err)
		}
		t, err := c.Workflow.Change(p, r.id, r.action, f)
		return reply(http.StatusOK, t, err)
	}
}
