package main

import (
	"context"
	"errors"
	"fmt"
	"os"

	"hapanta.local/checks/tools/launcher/internal/bundle"
	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/generation"
)

// Open verified only the small signed index. A matching generation can
// start without writing a temporary file or starting the finalizer.
func selectApplication(ctx context.Context, o options, index bundle.Index, root, rejected string, mismatch int) (*application, error) {
	m := compiler.Manifest{ID: index.ID, Version: index.Version, Publisher: index.Publisher, Identity: index.Identity}
	store, err := generation.Acquire(ctx, root, m)
	if err != nil {
		return nil, err
	}
	defer store.Close()
	current := store.Current()
	same := current != nil && !current.Result.Managed && current.Result.Identity == index.Identity &&
		current.Version == index.Version && current.Result.Profile == index.Profile &&
		current.Result.Compiler == index.Components[0].Digest && current.Result.Graph == index.Components[1].Digest &&
		current.Result.Support == index.Components[2].Digest
	if same {
		if o.explicitPolicy && !current.Approved(o.grants) {
			return nil, errors.New("different launch approvals, use --hapanta prepare to approve a new policy")
		}
		o.grants = current.Grants
	}
	rebuild := same && rejected != "" && current.Name == rejected
	monitor := true
	if !same || rebuild {
		reply, err := prepare(ctx, o, index, root, store, rebuild)
		if err != nil {
			var unavailable *stageError
			// No executable, publisher, HIR or grant may change in this
			// path. Pin rechecks the exact generation before CreateProcess.
			if !rebuild || mismatch != deviceMismatch || !errors.As(err, &unavailable) {
				return nil, err
			}
			monitor = false
			const warning = "GPU changed. Temporary storage is unavailable for compilation. Using the existing CPU implementation."
			if o.quiet {
				fmt.Fprintln(os.Stderr, warning)
			} else {
				message(index.ID, warning, 0x30)
			}
		}
		for _, warning := range reply.Warnings {
			fmt.Fprintln(os.Stderr, warning)
		}
	}
	if err := ctx.Err(); err != nil {
		return nil, err
	}
	image, err := store.Pin()
	if err != nil {
		return nil, err
	}
	defer image.Close()
	return startApplication(image, store.Current().Name, o.arguments, monitor)
}

func launch(ctx context.Context, o options, index bundle.Index, root string) (int, error) {
	rejected, mismatch := "", 0
	for {
		app, err := selectApplication(ctx, o, index, root, rejected, mismatch)
		if err != nil {
			return 1, err
		}
		status, changed, err := app.wait()
		if err != nil || !changed {
			return status, err
		}
		if rejected != "" {
			return 1, errors.New("hardware changed again during startup, retry on a stable machine")
		}
		rejected, mismatch = app.generation, status
	}
}
