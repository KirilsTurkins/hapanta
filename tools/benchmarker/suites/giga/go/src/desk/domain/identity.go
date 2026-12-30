package domain

import "strconv"

type Identity struct {
	ID, Tenant int
	Role       string
}

func ValidID(n int) bool { return n > 0 && n <= 999999 }
func ParseID(s string) (int, bool) {
	n, err := strconv.Atoi(s)
	return n, err == nil && ValidID(n) && strconv.Itoa(n) == s
}
