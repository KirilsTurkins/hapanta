package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"unicode/utf8"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
)

const usage = `App.exe [application arguments...]
App.exe --hapanta --version
App.exe --hapanta run|prepare|inspect|repair|rollback|uninstall
    [--root DIRECTORY] [--grant ROLE]... [--policy FILE.json]
    [--quiet] [--allow-unsigned] [-- application arguments...]

Run a desktop application directly. Use --hapanta run -- to forward
a literal leading --hapanta. Prepare a managed service once and start
the native executable at the returned path. --quiet uses explicit
approvals and writes one JSON result for management operations.
Policy maps roles to local configuration strings. Never place secrets
in launch settings. --allow-unsigned is for trusted development builds.`

type options struct {
	action, root                       string
	quiet, development, explicitPolicy bool
	grants                             map[string]string
	arguments                          []string
}

func (o *options) approve(name, value string) error {
	if name == "" || len(name) > 32 || strings.IndexFunc(name, func(c rune) bool { return c < 'a' || c > 'z' }) >= 0 ||
		len(value) > 32768 || strings.IndexByte(value, 0) >= 0 || !utf8.ValidString(value) {
		return errors.New("invalid launch policy field")
	}
	if _, exists := o.grants[name]; exists {
		return fmt.Errorf("duplicate approval for %s", name)
	}
	o.grants[name] = value
	return nil
}
func (o *options) policy(path string) error {
	if err := platform.OrdinaryFile(path); err != nil {
		return err
	}
	f, err := os.Open(path)
	if err != nil {
		return err
	}
	defer f.Close()
	raw, err := io.ReadAll(io.LimitReader(f, (1<<20)+1))
	if err != nil || len(raw) > 1<<20 || !utf8.Valid(raw) {
		return errors.New("invalid or oversized policy document")
	}
	dec := json.NewDecoder(bytes.NewReader(raw))
	if t, err := dec.Token(); err != nil || t != json.Delim('{') {
		return errors.New("expected a launch policy object")
	}
	for dec.More() {
		key, err := dec.Token()
		name, ok := key.(string)
		if err != nil || !ok {
			return errors.New("expected a launch role")
		}
		v, err := dec.Token()
		value, ok := v.(string)
		if err != nil || !ok {
			return errors.New("expected a local binding string")
		}
		if err := o.approve(name, value); err != nil {
			return err
		}
	}
	if t, err := dec.Token(); err != nil || t != json.Delim('}') || dec.Decode(new(any)) != io.EOF {
		return errors.New("trailing or incomplete launch policy")
	}
	return nil
}
func parse(args []string) (options, error) {
	o := options{action: "run", grants: map[string]string{}}
	if len(args) == 0 || args[0] != "--hapanta" {
		o.arguments = args
		return o, nil
	}
	if len(args) < 2 || args[1] == "--help" {
		return o, flag.ErrHelp
	}
	o.action, args = args[1], args[2:]
	if o.action == "run" {
		for i, word := range args {
			if word == "--" {
				o.arguments, args = args[i+1:], args[:i]
				break
			}
		}
	}
	flags := flag.NewFlagSet("App --hapanta", flag.ContinueOnError)
	flags.SetOutput(io.Discard)
	flags.BoolVar(&o.quiet, "quiet", false, "")
	flags.BoolVar(&o.development, "allow-unsigned", false, "")
	// Require a unique, explicit value for each path. In particular,
	// --root= must never silently select the default install directory.
	uniquePath := func(path *string) func(string) error {
		return func(value string) error {
			if *path != "" || value == "" {
				return errors.New("expected a single nonempty path")
			}
			*path = value
			return nil
		}
	}
	flags.Func("root", "", uniquePath(&o.root))
	var policy string
	flags.Func("policy", "", uniquePath(&policy))
	var grantError error
	flags.Func("grant", "", func(name string) error {
		if strings.ContainsRune(name, '=') {
			grantError = errors.New("--grant expects a role name. Use --policy FILE.json for configured roles")
		} else {
			grantError = o.approve(name, "")
		}
		return grantError
	})
	if err := flags.Parse(args); err != nil {
		// flag stops at the first error. A non-interactive deployment
		// must still receive the error even if --quiet comes later.
		for _, arg := range args {
			switch arg {
			case "--quiet", "-quiet", "-quiet=true", "--quiet=true":
				o.quiet = true
			}
		}
		// The flag package includes the original value in its error.
		// A misplaced local binding may contain private configuration.
		if grantError != nil {
			return o, grantError
		}
		return o, err
	}
	switch o.action {
	case "run", "prepare", "inspect", "repair", "rollback", "uninstall":
	default:
		return o, errors.New("unknown --hapanta action")
	}
	o.explicitPolicy = policy != "" || len(o.grants) != 0
	if flags.NArg() != 0 {
		return o, errors.New("unexpected launcher arguments, use -- before application arguments")
	}
	if o.action == "uninstall" || o.action == "inspect" {
		if policy != "" || len(o.grants) > 0 {
			return o, errors.New("inspection and removal do not accept local grants")
		}
	} else if policy != "" {
		if err := o.policy(policy); err != nil {
			return o, err
		}
	}
	return o, nil
}
func (o options) destination(id, publisher, deployment string) (string, error) {
	path := o.root
	if path == "" {
		local, err := os.UserCacheDir()
		if err != nil {
			return "", err
		}
		if publisher == "" {
			publisher = "development"
		}
		path = filepath.Join(local, "Hapanta", deployment, publisher, id)
	}
	return platform.Local(path)
}

// No ambient grants. For interactive use, propose only simple local
// roles, and require consent for the whole displayed set. Roles that
// may need explicit binding descriptors require the caller's policy.
func (o options) permissions(m compiler.Manifest) ([]string, error) {
	if o.action == "uninstall" || o.action == "inspect" {
		return nil, nil
	}
	allowed := map[string]bool{}
	for _, role := range m.Optional {
		allowed[role] = true
	}
	for _, role := range m.Required {
		allowed[role] = true
		if _, ok := o.grants[role]; ok {
			continue
		}
		if !o.quiet {
			switch role {
			case "argv", "stdout", "stdin", "terminal", "clock", "timer", "lifecycle", "window", "entropy", "deploy":
				o.grants[role] = ""
				continue
			}
		}
		return nil, fmt.Errorf("missing required release role %s, supply --grant or --policy", role)
	}
	var roles []string
	for role := range o.grants {
		if !allowed[role] {
			return nil, fmt.Errorf("undeclared release role %s", role)
		}
		roles = append(roles, role)
	}
	sort.Strings(roles)
	return roles, nil
}
