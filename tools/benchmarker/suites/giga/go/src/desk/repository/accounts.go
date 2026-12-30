package repository

import (
	"strconv"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

func (r *Database) Account(id int) (domain.Identity, string, error) {
	row := r.query("SELECT tenant,kind,proof FROM accounts WHERE id=?", id)
	if row[0] == "NONE" {
		return domain.Identity{}, "", domain.Denied
	}
	if len(row) != 4 || row[0] != "ROW" {
		return domain.Identity{}, "", domain.Storage
	}
	tenant, err := strconv.Atoi(row[1])
	if err != nil {
		return domain.Identity{}, "", domain.Storage
	}
	return domain.Identity{ID: id, Tenant: tenant, Role: row[2]}, row[3], nil
}
