package repository

import (
	"strconv"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain/tickets"
)

func (r *Database) Ticket(tenant, id int) (tickets.Ticket, error) {
	row := r.query("SELECT owner_id,agent,priority,title,phase,revision FROM tickets WHERE tenant=? AND id=?", tenant, id)
	if row[0] == "NONE" {
		return tickets.Ticket{}, domain.Missing
	}
	if len(row) != 7 || row[0] != "ROW" {
		return tickets.Ticket{}, domain.Storage
	}
	t := tickets.Ticket{ID: id, Title: row[4], State: row[5]}
	for i, field := range []*int{&t.Owner, &t.Agent, &t.Priority, nil, nil, &t.Revision} {
		if field != nil {
			n, err := strconv.Atoi(row[i+1])
			if err != nil {
				return tickets.Ticket{}, domain.Storage
			}
			*field = n
		}
	}
	return t, nil
}

func (r *Database) Insert(tenant int, t tickets.Ticket) error {
	row := r.query("INSERT INTO tickets(tenant,id,owner_id,agent,priority,title,phase,revision) VALUES(?,?,?,?,?,?,?,?)", tenant, t.ID, t.Owner, t.Agent, t.Priority, t.Title, t.State, t.Revision)
	return writeResult(row, "DUP", domain.DuplicateTicket)
}

func (r *Database) Update(tenant int, t tickets.Ticket) error {
	row := r.query("UPDATE tickets SET agent=?,phase=?,revision=? WHERE tenant=? AND id=? AND revision=?", t.Agent, t.State, t.Revision, tenant, t.ID, t.Revision-1)
	return writeResult(row, "NONE", domain.Stale)
}

func (r *Database) Summary(tenant int) (tickets.Summary, error) {
	row := r.query("SELECT COUNT(CASE WHEN phase='claimed' THEN 1 END),COUNT(CASE WHEN phase='open' THEN 1 END),COUNT(CASE WHEN phase='resolved' THEN 1 END) FROM tickets WHERE tenant=?", tenant)
	if len(row) != 4 || row[0] != "ROW" {
		return tickets.Summary{}, domain.Storage
	}
	var counts tickets.Summary
	for i, field := range []*int{&counts.Claimed, &counts.Open, &counts.Resolved} {
		n, err := strconv.Atoi(row[i+1])
		if err != nil {
			return tickets.Summary{}, domain.Storage
		}
		*field = n
	}
	return counts, nil
}
