package main

import (
	"fmt"
	"strconv"
	"strings"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/resources"
)

func watchLimit() (int, error) {
	line := resources.Application()
	if value, ok := strings.CutSuffix(line, "\n"); ok {
		line = strings.TrimSuffix(value, "\r")
	}
	raw, found := strings.CutPrefix(line, "watches.limit=")
	limit, err := strconv.Atoi(raw)
	if !found || err != nil || limit < 1 || limit > 32 || raw != strconv.Itoa(limit) {
		return 0, fmt.Errorf("invalid watches.limit in application.properties")
	}
	return limit, nil
}
