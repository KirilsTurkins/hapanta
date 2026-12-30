package app

import "testing"

func TestLoopInspection(t *testing.T) {
	env := installed(t)
	src := env.write(t, deferredWrites)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Collect  bound function, 3 private vector states", "\nloop $", "private arrays", "  publish v", "  assign v", "  range v")
	excludeText(t, env.compiler(t, "explain", src, "--no-opt", "--ir"), "\nloop $")
	excludeText(t, env.compiler(t, "explain", src, "--ir-before"), "\nloop $")
}
