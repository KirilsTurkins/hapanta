package tickets

import "hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"

type Ticket struct {
	Agent    int    `json:"agent" xml:"agent"`
	ID       int    `json:"id" xml:"id"`
	Owner    int    `json:"owner" xml:"owner"`
	Priority int    `json:"priority" xml:"priority"`
	Revision int    `json:"revision" xml:"revision"`
	State    string `json:"state" xml:"state"`
	Title    string `json:"title" xml:"title"`
}

func Open(p domain.Identity, cmd Create) Ticket {
	return Ticket{ID: cmd.ID, Owner: p.ID, Priority: cmd.Priority, Revision: 1, State: "open", Title: cmd.Title}
}

func (t *Ticket) Transition(p domain.Identity, action string, revision int) error {
	if action == "resolve" && t.Agent != 0 && t.Agent != p.ID {
		return domain.Forbidden
	}
	if t.Revision != revision {
		return domain.Stale
	}
	switch {
	case action == "claim" && t.State == "open":
		t.State, t.Agent = "claimed", p.ID
	case action == "resolve" && t.State == "claimed":
		t.State = "resolved"
	case action == "reopen" && t.State == "resolved":
		t.State, t.Agent = "open", 0
	default:
		return domain.InvalidState
	}
	t.Revision++
	return nil
}

type Summary struct {
	Claimed  int `json:"claimed" xml:"claimed"`
	Open     int `json:"open" xml:"open"`
	Resolved int `json:"resolved" xml:"resolved"`
}
