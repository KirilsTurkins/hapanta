package repository

import (
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain/tickets"
)

func (r *Database) Event(p domain.Identity, op int, t tickets.Ticket) error {
	row := r.query("INSERT INTO events(tenant,op,ticket,actor,phase,revision) VALUES(?,?,?,?,?,?)", p.Tenant, op, t.ID, p.ID, t.State, t.Revision)
	return writeResult(row, "DUP", domain.DuplicateOperation)
}
