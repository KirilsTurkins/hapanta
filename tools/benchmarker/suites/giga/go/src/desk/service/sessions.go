package service

import (
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/domain"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/security"
)

type AccountReader interface {
	Account(id int) (domain.Identity, string, error)
}

type Sessions struct {
	Accounts AccountReader
	LoginKey []byte
	Tokens   security.Tokens
}

func (s Sessions) Login(id int, key string) (string, error) {
	p, proof, err := s.Accounts.Account(id)
	if err != nil {
		return "", err
	}
	if !security.Matches(s.LoginKey, key, proof) {
		return "", domain.Denied
	}
	return s.Tokens.Issue(p), nil
}
