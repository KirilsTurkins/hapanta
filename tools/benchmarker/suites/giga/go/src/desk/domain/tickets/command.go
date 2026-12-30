package tickets

import (
	"regexp"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
)

type Create struct {
	ID       int    `json:"id" xml:"id"`
	Op       int    `json:"op" xml:"op"`
	Priority int    `json:"priority" xml:"priority"`
	Title    string `json:"title" xml:"title"`
}

type Change struct {
	Op       int `json:"op" xml:"op"`
	Revision int `json:"revision" xml:"revision"`
}

var titlePattern = regexp.MustCompile(`^[a-zA-Z0-9 .-]{1,60}$`)

func (f Create) Valid() bool {
	return domain.ValidID(f.ID) && domain.ValidID(f.Op) && f.Priority >= 1 && f.Priority <= 5 && titlePattern.MatchString(f.Title)
}

func (f Change) Valid() bool {
	return domain.ValidID(f.Op) && domain.ValidID(f.Revision)
}
