package progress

import (
	"context"
	"time"
)

type indicator interface {
	canceled() bool
	close()
}

// Run the work on the caller's goroutine. Avoid creating UI for quiet or
// short operations. Cancellation only aborts work before its commit point.
func Run(ctx context.Context, quiet bool, action, app string, work func(context.Context) error) error {
	if quiet {
		return work(ctx)
	}
	return monitor(ctx, 600*time.Millisecond, func() indicator { return show(action, app) }, work)
}

func monitor(parent context.Context, delay time.Duration, open func() indicator, work func(context.Context) error) error {
	ctx, cancel := context.WithCancel(parent)
	defer cancel()
	finished := make(chan struct{})
	closed := make(chan struct{})
	go func() {
		defer close(closed)
		timer := time.NewTimer(delay)
		defer timer.Stop()
		select {
		case <-finished:
			return
		case <-ctx.Done():
			return
		case <-timer.C:
		}
		view := open()
		if view == nil {
			return
		}
		defer view.close()
		ticker := time.NewTicker(120 * time.Millisecond)
		defer ticker.Stop()
		for {
			select {
			case <-finished:
				return
			case <-ctx.Done():
				return
			case <-ticker.C:
				if view.canceled() {
					cancel()
					<-finished
					return
				}
			}
		}
	}()
	defer func() { close(finished); <-closed }()
	return work(ctx)
}
