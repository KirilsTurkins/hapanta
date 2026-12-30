package service

import (
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain/tickets"
)

// A ticket and its audit event always use the same transaction.
type TicketStore interface {
	Begin() bool
	Commit() bool
	Rollback() bool
	Ticket(tenant, id int) (tickets.Ticket, error)
	Insert(tenant int, t tickets.Ticket) error
	Update(tenant int, t tickets.Ticket) error
	Event(p domain.Identity, op int, t tickets.Ticket) error
	Summary(tenant int) (tickets.Summary, error)
}

type Workflow struct{ Store TicketStore }

func (w Workflow) Summary(p domain.Identity) (tickets.Summary, error) {
	return w.Store.Summary(p.Tenant)
}

func (w Workflow) Read(p domain.Identity, id int) (tickets.Ticket, error) {
	t, err := w.Store.Ticket(p.Tenant, id)
	if err == nil && p.Role == "member" && t.Owner != p.ID {
		return tickets.Ticket{}, domain.Forbidden
	}
	return t, err
}

func (w Workflow) mutate(p domain.Identity, op int, write func() (tickets.Ticket, error)) (tickets.Ticket, error) {
	if !w.Store.Begin() {
		return tickets.Ticket{}, domain.Storage
	}
	t, err := write()
	if err == nil {
		err = w.Store.Event(p, op, t)
	}
	if err == nil && w.Store.Commit() {
		return t, nil
	}
	if !w.Store.Rollback() || err == nil {
		return tickets.Ticket{}, domain.Storage
	}
	return tickets.Ticket{}, err
}

func (w Workflow) Create(p domain.Identity, cmd tickets.Create) (tickets.Ticket, error) {
	return w.mutate(p, cmd.Op, func() (tickets.Ticket, error) {
		t := tickets.Open(p, cmd)
		return t, w.Store.Insert(p.Tenant, t)
	})
}

func (w Workflow) Change(p domain.Identity, id int, action string, cmd tickets.Change) (tickets.Ticket, error) {
	return w.mutate(p, cmd.Op, func() (tickets.Ticket, error) {
		t, err := w.Read(p, id)
		if err != nil {
			return t, err
		}
		if err = t.Transition(p, action, cmd.Revision); err != nil {
			return t, err
		}
		return t, w.Store.Update(p.Tenant, t)
	})
}
