package main

import (
	"fmt"
	"os"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/api"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/controller"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/repository"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/security"
	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/service"
)

func run() error {
	if len(os.Args) != 3 {
		return fmt.Errorf("two fixture keys required")
	}
	limit, err := watchLimit()
	if err != nil {
		return err
	}
	db := repository.Open(os.Stdin, os.Stdout)
	app := controller.TicketController{
		Sessions: service.Sessions{
			Accounts: db, LoginKey: []byte(os.Args[2]),
			Tokens: security.Tokens{Signing: []byte(os.Args[1])},
		},
		Workflow: service.Workflow{Store: db},
	}
	return api.Serve(os.Stderr, app, limit)
}

func main() {
	if err := run(); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
