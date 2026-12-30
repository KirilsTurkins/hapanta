// Command launcher is the immutable offline Windows application launcher.
// Only preparation and maintenance unpack the pinned local compiler.
package main

import (
	"context"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"os"
	"os/signal"
	"path/filepath"
	"strings"
	"syscall"
	"time"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/bundle"
	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/generation"
	"hapanta.local/checks/tools/launcher/internal/platform"
	"hapanta.local/checks/tools/launcher/internal/progress"
)

var messageBox = platform.DLL("user32.dll").NewProc("MessageBoxW")
var canceled = errors.New("launcher canceled")

func message(title, text string, style uintptr) bool {
	caption, _ := syscall.UTF16PtrFromString(title)
	content, err := syscall.UTF16PtrFromString(strings.ReplaceAll(text, "\x00", "�"))
	if err != nil {
		return false
	}
	answer, _, _ := messageBox.Call(0, uintptr(unsafe.Pointer(content)), uintptr(unsafe.Pointer(caption)), style)
	return answer == 1
}
func list(items []string) string {
	if len(items) == 0 {
		return "none"
	}
	return strings.Join(items, ", ")
}
func prompt(o options, m compiler.Manifest, root string, roles []string) bool {
	if o.quiet {
		return true
	}
	identity := m.Publisher
	if identity == "" {
		identity = "unsigned development build"
	}
	text := fmt.Sprintf("%s %s\nPublisher SHA-256   %s\n\nRequired roles   %s\nOptional roles   %s", m.ID, m.Version, identity, list(m.Required), list(m.Optional))
	if o.action == "inspect" {
		message("Application details", text+"\nRelease   "+m.Identity, 0x40)
		return true
	}
	if _, ok := o.grants["deploy"]; ok {
		text += "\n\nDeployment allows creating directories, running installed programs and changing your user PATH. Only approve trusted publishers."
	}
	text += "\n\nLocation   " + root
	switch o.action {
	case "run":
		text += "\n\nAllow these roles and optimize this application for this computer?\n" + list(roles)
	case "uninstall":
		text += "\n\nRemove this application and its retained generation? Personal data is preserved."
	case "rollback":
		text += "\n\nRestore the previous verified installation with these same approvals?\n" + list(roles)
	case "repair":
		text += "\n\nRecompile this application for this computer?\nApproved roles   " + list(roles)
	default:
		text += "\n\nPrepare this application for this computer?\nApproved roles   " + list(roles)
	}
	return message("Hapanta", text, 0x121)
}

type response struct {
	Deployment  string             `json:"deployment"`
	Action      string             `json:"action"`
	ID          string             `json:"id"`
	Version     string             `json:"version,omitempty"`
	Identity    string             `json:"identity,omitempty"`
	Publisher   string             `json:"publisher"`
	Path        string             `json:"path,omitempty"`
	Notice      string             `json:"notice,omitempty"`
	Profile     string             `json:"profile,omitempty"`
	Description *compiler.Manifest `json:"description,omitempty"`
	Components  []bundle.Component `json:"components,omitempty"`
	Native      *compiler.Result   `json:"native,omitempty"`
	Warnings    []string           `json:"warnings,omitempty"`
}

func removeStage(dir string) error {
	var problems []error
	for _, name := range []string{compiler.Application, compiler.Worker, compiler.Support, compiler.Candidate, compiler.Notice} {
		if err := os.Remove(filepath.Join(dir, name)); err != nil && !errors.Is(err, os.ErrNotExist) {
			problems = append(problems, err)
		}
	}
	if err := os.Remove(dir); err != nil {
		problems = append(problems, err)
	}
	return errors.Join(problems...)
}

// A staging failure precedes any publisher or component validation in
// prepare. Distinguish it from authentication, policy and activation errors.
type stageError struct{ error }

func (e *stageError) Unwrap() error { return e.error }

func prepare(ctx context.Context, o options, index bundle.Index, root string, store *generation.Store, rebuild bool) (reply response, err error) {
	title := "Checking the release and compiler"
	if rebuild {
		title = "Hardware changed. Optimizing for this computer"
		if o.quiet {
			fmt.Fprintln(os.Stderr, title+".")
		}
	}
	dir, err := platform.Stage(os.TempDir(), "hapanta-launcher-")
	if err != nil {
		return reply, &stageError{err}
	}
	defer func() {
		if e := removeStage(dir); e != nil {
			failure := fmt.Errorf("unable to remove staging files: %w", e)
			if err != nil {
				err = errors.Join(err, failure)
			} else {
				reply.Warnings = append(reply.Warnings, failure.Error())
			}
		}
	}()
	var staged *bundle.Files
	var m compiler.Manifest
	defer func() {
		if staged != nil {
			staged.Close()
		}
	}()
	err = progress.Run(ctx, o.quiet, title, index.ID, func(step context.Context) error {
		var e error
		staged, e = index.Stage(step, dir)
		if e != nil {
			return e
		}
		m, e = staged.Inspect(step, dir)
		if e != nil {
			return e
		}
		if e = index.Check(m); e != nil {
			return e
		}
		return step.Err()
	})
	if err != nil {
		return reply, err
	}
	roles, err := o.permissions(m)
	if err != nil {
		return reply, err
	}
	if !rebuild && (o.action != "run" || len(roles) > 0) && !prompt(o, m, root, roles) {
		return reply, canceled
	}
	reply = response{Action: o.action, Deployment: index.Deployment, ID: m.ID, Version: m.Version, Identity: m.Identity, Publisher: m.Publisher, Profile: index.Profile}
	if o.action == "inspect" {
		reply.Description = &m
		reply.Components = index.Components
		return reply, nil
	}
	if err := ctx.Err(); err != nil {
		return reply, err
	}
	if store == nil {
		store, err = generation.Open(root, m, o.action == "prepare")
		if err != nil {
			return reply, err
		}
		defer store.Close()
	} else if err := store.Bind(m); err != nil {
		return reply, err
	}
	if g := store.Current(); g != nil && g.Result.Managed != (index.Deployment == "managed") {
		return reply, errors.New("different deployment policies require separate directories")
	}
	switch o.action {
	case "uninstall":
		reply.Warnings, err = store.Uninstall()
		reply.Version, reply.Identity, reply.Profile = "", "", ""
		return reply, err
	case "rollback":
		err = progress.Run(ctx, o.quiet, "Checking the previous installation", m.ID, func(step context.Context) error {
			var e error
			reply.Warnings, e = store.Rollback(step, dir, o.grants)
			return e
		})
	case "run", "prepare", "repair":
		if !rebuild {
			title = "Optimizing for this computer"
		}
		err = progress.Run(ctx, o.quiet, title, m.ID, func(step context.Context) error {
			var e error
			reply.Warnings, e = store.Install(step, dir, staged.Inputs, index.Profile, o.grants, rebuild || o.action == "repair")
			return e
		})
	default:
		return reply, errors.New("unsupported launcher action")
	}
	if err != nil {
		return reply, err
	}
	active := store.Current()
	reply.Path = store.Path
	reply.Notice = store.Notice()
	reply.Version = active.Version
	reply.Native = &active.Result
	reply.Identity = active.Result.Identity
	reply.Profile = active.Result.Profile
	return reply, nil
}

func invoke(ctx context.Context, o options) (response, int, error) {
	index, err := bundle.Open(func() bool {
		return o.development || !o.quiet && message("Unsigned development application",
			"This development build has no verified publisher. Continue only if you created it or trust its source.", 0x131)
	})
	if err != nil {
		return response{}, 1, err
	}
	var root string
	if o.action != "inspect" {
		root, err = o.destination(index.ID, index.Publisher, index.Deployment)
		if err != nil {
			return response{}, 1, err
		}
	}
	if o.action == "run" {
		if index.Deployment == "managed" {
			return response{}, 1, errors.New("managed service: use --hapanta prepare and start the returned native executable directly")
		}
		code, err := launch(ctx, o, index, root)
		return response{}, code, err
	}
	reply, err := prepare(ctx, o, index, root, nil, false)
	return reply, 0, err
}

// Set by the toolchain build. A plain --version belongs to the application.
var toolVersion string

func execute(args []string) int {
	if len(args) == 2 && args[0] == "--hapanta" && args[1] == "--version" {
		fmt.Fprintln(os.Stdout, "Hapanta", toolVersion)
		return 0
	}
	o, err := parse(args)
	if errors.Is(err, flag.ErrHelp) {
		if o.quiet {
			fmt.Fprintln(os.Stdout, usage)
		} else {
			message("Hapanta", usage, 0x40)
		}
		return 0
	}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt)
	defer stop()
	ctx, cancel := context.WithTimeout(ctx, 10*time.Minute)
	defer cancel()
	var reply response
	var code int
	if err == nil {
		reply, code, err = invoke(ctx, o)
	}
	if err != nil {
		if o.quiet {
			_ = json.NewEncoder(os.Stderr).Encode(map[string]string{"error": err.Error()})
		} else if !errors.Is(err, canceled) && !errors.Is(err, context.Canceled) {
			message("Hapanta could not start", err.Error(), 0x10)
		}
		if errors.Is(err, canceled) || errors.Is(err, context.Canceled) {
			return 2
		}
		return 1
	}
	if o.action == "run" {
		return code
	}
	if o.quiet {
		_ = json.NewEncoder(os.Stdout).Encode(reply)
	} else if o.action != "inspect" {
		text := reply.ID + " has been removed."
		if reply.Path != "" {
			text = reply.ID + " " + reply.Version + " is ready.\n\n" + reply.Path
		}
		if reply.Notice != "" {
			text += "\n\nNotices\n" + reply.Notice
		}
		if len(reply.Warnings) > 0 {
			text += "\n\n" + strings.Join(reply.Warnings, "\n")
		}
		message("Hapanta", text, 0x40)
	}
	return 0
}
func main() { os.Exit(execute(os.Args[1:])) }
