package service

import (
	"slices"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain/watches"
)

type key struct{ tenant, owner, id int }

// Each connection has a single HTTP/1.1 handler at a time. No map is shared.
type Subscriptions struct {
	limit int
	rules map[key]watches.Watch
}

func NewSubscriptions(limit int) Subscriptions {
	return Subscriptions{limit: limit, rules: make(map[key]watches.Watch)}
}

func (s *Subscriptions) Put(p domain.Identity, id int, f watches.Filter) (watches.Watch, bool, error) {
	k := key{p.Tenant, p.ID, id}
	_, exists := s.rules[k]
	if !exists && len(s.rules) >= s.limit {
		return watches.Watch{}, false, domain.WatchLimit
	}
	w := watches.Watch{ID: id, Filter: f}
	s.rules[k] = w
	return w, !exists, nil
}

func (s *Subscriptions) Fetch(p domain.Identity, id int, remove bool) (watches.Watch, error) {
	k := key{p.Tenant, p.ID, id}
	w, ok := s.rules[k]
	if !ok {
		return w, domain.Missing
	}
	if remove {
		delete(s.rules, k)
	}
	return w, nil
}

func (s *Subscriptions) Match(p domain.Identity, event watches.Filter) []int {
	ids := []int{}
	for k, w := range s.rules {
		if k.tenant == p.Tenant && k.owner == p.ID && w.Matches(event) {
			ids = append(ids, w.ID)
		}
	}
	slices.Sort(ids)
	return ids
}
