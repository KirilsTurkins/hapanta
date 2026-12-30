package progress

import (
	"context"
	"errors"
	"testing"
	"time"
)

type control struct{ closed bool }

func (*control) canceled() bool { return true }
func (c *control) close()       { c.closed = true }

func TestCancellation(t *testing.T) {
	ctx, stop := context.WithTimeout(context.Background(), 5*time.Second)
	defer stop()
	test := &control{}
	err := monitor(ctx, 0, func() indicator { return test }, func(work context.Context) error { <-work.Done(); return work.Err() })
	if !errors.Is(err, context.Canceled) || !test.closed {
		t.Fatalf("canceled operation: %v", err)
	}
	opened := false
	err = monitor(ctx, time.Hour, func() indicator { opened = true; return nil }, func(context.Context) error { return nil })
	if err != nil || opened {
		t.Fatal("short operation showed progress")
	}
}

func TestDialogInterface(t *testing.T) {
	// Instantiate and release without displaying an interactive window.
	d := createDialog()
	if d == nil {
		t.Skip("Windows Shell progress is unavailable")
	}
	defer d.release()
	if d.v == nil || d.v.start == 0 || d.v.stop == 0 || d.v.canceled == 0 {
		t.Fatal("missing IProgressDialog interface")
	}
}
