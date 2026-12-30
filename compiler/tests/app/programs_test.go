package app

import (
	"strings"
	"testing"
)

type planCheck struct {
	text    string
	count   int
	minimum bool
}

func contains(s string) planCheck       { return atLeast(1, s) }
func atLeast(n int, s string) planCheck { return planCheck{s, n, true} }
func exactly(n int, s string) planCheck { return planCheck{s, n, false} }

func checkPlan(t *testing.T, plan string, checks ...planCheck) {
	t.Helper()
	for _, c := range checks {
		n := strings.Count(plan, c.text)
		if n < c.count || (!c.minimum && n != c.count) {
			mode := "exactly"
			if c.minimum {
				mode = "at least"
			}
			t.Fatalf("got %d occurrences of %q, want %s %d\n%s", n, c.text, mode, c.count, plan)
		}
	}
}

var applications = []struct {
	path       string
	assertions int
	checks     []planCheck
}{
	{"tools/benchmarker/suites/macro/analytics/analytics.hap", 1, nil},
	{"tools/benchmarker/suites/macro/compression/compression.hap", 1, nil},
	{"tools/benchmarker/suites/macro/computation/computation.hap", 1, nil},
	{"tools/benchmarker/suites/macro/database/database.hap", 1, nil},
	{"tools/benchmarker/suites/macro/graph/graph.hap", 1, nil},
	{"tools/benchmarker/suites/macro/image/image.hap", 1, nil},
	{"tools/benchmarker/suites/macro/marketplace/marketplace.hap", 1, nil},
	{"tools/benchmarker/suites/macro/serialization/serialization.hap", 1, nil},
	{"compiler/tests/regression/vocabulary.hap", 85, []planCheck{
		contains("shared classification for 7 uses"),
	}},
	{"compiler/tests/regression/numerics.hap", 8, []planCheck{
		contains("contraction"),
	}},
	{"compiler/tests/regression/workspace/orders/tests.hap", 10, []planCheck{
		exactly(1, "without record arrays"),
	}},
	{"compiler/tests/regression/workspace/arrays/tests.hap", 10, nil},
	{"compiler/tests/regression/workspace/shop/tests.hap", 5, nil},
	{"compiler/tests/regression/workspace/capacity/tests.hap", 5, nil},
	{"compiler/tests/regression/workspace/dispatch/tests.hap", 13, nil},
	{"compiler/tests/regression/edges.hap", 10, nil},
	{"compiler/tests/regression/dense.hap", 7, nil},
	{"compiler/tests/regression/json.hap", 6, nil},
	{"compiler/tests/regression/library.hap", 8, []planCheck{
		contains("moving sum"),
		contains("(shared)"),
	}},
	{"compiler/tests/regression/regions.hap", 10, []planCheck{
		contains("3 array operations"),
		contains("fused ordered sum"),
		contains("reused=1"),
	}},
	{"compiler/tests/regression/groups.hap", 11, []planCheck{
		contains("grouped sum in encounter order"),
		contains("grouped min in encounter order"),
		contains("grouped max in encounter order"),
		contains("grouped and in encounter order"),
		contains("grouped or in encounter order"),
		contains("grouped xor in encounter order"),
		contains("shared classification"),
	}},
	{"compiler/tests/regression/recursion.hap", 7, nil},
	{"compiler/tests/regression/dispatch.hap", 4, nil},
	{"compiler/tests/regression/analysis/tests.hap", 7, []planCheck{
		contains("fused pairwise sum"),
		contains("fused ordered sum"),
		contains("guarded buffer reuse"),
	}},
	{"compiler/tests/regression/telemetry/tests.hap", 4, nil},
	{"compiler/tests/regression/products.hap", 11, []planCheck{
		exactly(9, "without record arrays"),
	}},
	{"compiler/tests/regression/ranges.hap", 12, []planCheck{
		exactly(6, "exact range sum"),
	}},
	{"compiler/tests/regression/fma.hap", 5, nil},
	{"compiler/tests/regression/grade.hap", 9, []planCheck{
		exactly(9, "stable grade and gather"),
	}},
	{"compiler/tests/regression/filter.hap", 11, []planCheck{
		exactly(18, "comparison and selection"),
		exactly(3, "count without output storage"),
		exactly(3, "ordered sum with bounded filter storage"),
	}},
	{"compiler/tests/regression/storage.hap", 20, []planCheck{
		contains("early release"),
		contains("guarded buffer reuse"),
	}},
	{"compiler/tests/regression/axis.hap", 12, []planCheck{
		contains("ordered axis sum"),
		contains("ordered axis scan"),
		contains("ordered row sum paired inputs"),
		contains("ordered row sum of squares"),
		contains("2 array operations"),
	}},
	{"compiler/tests/regression/broadcast.hap", 8, []planCheck{
		contains("hoisted scalar"),
		contains("ordered axis scan scalar broadcast"),
		contains("fused pairwise sum scalar broadcast"),
	}},
	{"compiler/tests/regression/reductions.hap", 11, []planCheck{
		contains("i32 checked sum"),
		contains("i32 checked scan"),
	}},
	{"compiler/tests/regression/extremes.hap", 9, []planCheck{
		contains("fused minimum"),
		contains("fused maximum"),
		contains("3 array operations"),
	}},
	{"compiler/tests/regression/partial.hap", 9, []planCheck{
		contains("bounded stable grade for take"),
		exactly(0, "shared permutation  bounded"),
	}},
	{"compiler/tests/regression/closures.hap", 4, []planCheck{
		contains("Removed unused metadata"),
		contains("fused ordered sum"),
	}},
	{"compiler/tests/regression/layout.hap", 18, []planCheck{
		exactly(16, "transposed reduction without a copy"),
		contains("The transpose can disappear into a row sum of squares  3 array operations"),
		exactly(2, "cancelled two transposes"),
		exactly(8, "reversed slice without a full reversal"),
		exactly(3, "transpose metadata only"),
		exactly(0, "Other consumers still see the full permutation  transposed"),
	}},
	{"compiler/tests/regression/gram.hap", 9, []planCheck{
		exactly(5, "symmetric Gram matrix"),
		contains("f32 contraction"),
		contains("f64 contraction"),
		contains("2 kernels"),
		exactly(0, "range proof"),
		exactly(2, "symmetric column Gram matrix"),
		exactly(3, "row products with packed transpose"),
		exactly(0, "Two distinct arguments use the general product  symmetric Gram matrix"),
		exactly(0, "A separately observed transpose is kept  symmetric Gram matrix"),
		exactly(0, "Checked products preserve their ordinary path  symmetric Gram matrix"),
	}},
	{"compiler/tests/regression/windows.hap", 10, []planCheck{
		contains("dynamic moving sum"),
		contains("sliding min"),
		contains("sliding max"),
	}},
	{"compiler/tests/regression/outer.hap", 14, []planCheck{
		contains("ordered outer sum"),
		contains("exact distributive sum"),
		contains("quantified comparison"),
		contains("outer product by row"),
		exactly(0, "Only discard an unshared table  ordered sum without"),
	}},
	{"compiler/tests/regression/project.hap", 7, []planCheck{
		exactly(7, "fused named-axis map"),
		exactly(2, "fused named-axis row reduction"),
		contains("shared row vector"),
		contains("three inputs, two scalars"),
	}},
	{"compiler/tests/regression/generators.hap", 8, []planCheck{
		contains("Fill  constant cell fill"),
		contains("9 uses without index storage"),
		exactly(0, "Escaping ranges stay concrete  checked range extent"),
	}},
	{"compiler/tests/regression/predicates.hap", 8, []planCheck{
		contains("two comparisons in one pass"),
		contains("count flags without index storage"),
		contains("odd without a flag vector"),
		contains("two thresholds"),
	}},
	{"compiler/tests/regression/integer_products.hap", 13, []planCheck{
		contains("exact multiply and sum"),
		contains("range proof"),
		contains("exact dot without 2 reversals"),
		contains("exact dot without 1 reversal"),
		exactly(0, "An observed reversal stays available  exact dot"),
	}},
	{"compiler/tests/regression/pipe.hap", 6, []planCheck{
		contains("4 checked operations, ordered faults, sum"),
		contains("ordered faults, scan"),
		contains("ordered faults, map"),
	}},
	{"compiler/tests/regression/differences.hap", 10, []planCheck{
		exactly(8, "finite differences"),
		contains("at most 17 samples"),
		exactly(0, "A full array can escape  finite differences"),
	}},
	{"compiler/tests/regression/segments.hap", 10, []planCheck{
		exactly(13, "finite differences"),
		contains("at most 3 samples"),
		exactly(0, "Independently sliced frames  finite differences"),
		exactly(0, "An escaping slice still contains every element  finite differences"),
	}},
	{"compiler/tests/regression/strides.hap", 13, []planCheck{
		exactly(23, "affine gather without an index array"),
		exactly(7, "bounded affine gather"),
		atLeast(8, "bounded row selection"),
		exactly(0, "Another use needs the whole column  bounded"),
		exactly(0, "Nonlinear indices still work  finite differences"),
		exactly(0, "Other observers need the full index array  finite differences"),
	}},
	{"compiler/tests/regression/weights.hap", 11, []planCheck{
		exactly(8, "weighted reduction"),
		exactly(0, "Escaping source before a merge  weighted"),
		exactly(0, "Escaping result after a merge  weighted"),
		exactly(0, "Checked pair trees remain breadth first  weighted"),
	}},
	{"compiler/tests/regression/equations.hap", 6, []planCheck{
		contains("private records or equation sets"),
	}},
	{"compiler/tests/regression/field_columns.hap", 9, []planCheck{
		exactly(2, "read fields before expanding records"),
		contains("Repeated labels skip empty runs  pass repeat counts to monadic each"),
		exactly(0, "Observed records remain values  read fields"),
	}},
	{"compiler/tests/regression/quotients.hap", 7, []planCheck{
		atLeast(8, "one exact division per total"),
		exactly(0, "The individual ratios escape  one exact"),
	}},
	{"compiler/tests/regression/inline_integer.hap", 7, []planCheck{
		contains("inlined exact equation Quartic"),
		contains("inlined exact equation Total"),
		contains("weighted reduction over 1"),
		contains("at most 5 samples"),
		exactly(0, "inlined exact equation Ignore"),
		exactly(0, "inlined exact equation Right"),
		exactly(0, "inlined exact equation Captured"),
		exactly(0, "inlined exact equation Law"),
		exactly(0, "inlined exact equation FirstTwo"),
	}},
	{"compiler/tests/regression/limits.hap", 11, nil},
	{"compiler/tests/regression/bitmaps.hap", 7, []planCheck{
		exactly(5, "one bit per row"),
		contains("selection bits"),
		exactly(0, "Escape on an input prevents a partial rewrite  packed"),
		exactly(0, "Escape on a result keeps its original flags  packed"),
	}},
	{"compiler/tests/regression/ordering.hap", 18, []planCheck{
		contains("shared stable permutation"),
		contains("inverse permutation"),
		contains("read positions without an exact index vector"),
		contains("permutation summary without sorting"),
		contains("bounded gather from a shared permutation"),
		atLeast(5, "shared partial grade with bounded column reads"),
	}},
	{"compiler/tests/regression/compact.hap", 9, []planCheck{
		contains("bounded stable filter for take"),
		contains("pairwise sum with bounded filter storage"),
		contains("ordered sum with bounded filter storage"),
	}},
}

func TestPrograms(t *testing.T) {
	i := installed(t)
	for _, app := range applications {
		t.Run(app.path, func(t *testing.T) {
			if *reference {
				plan := i.test(t, app.path, app.assertions, "--no-opt", "--scalar")
				checkPlan(t, plan, contains("0 kernels"), exactly(0, "shared classification"))
				return
			}
			checkPlan(t, i.test(t, app.path, app.assertions), app.checks...)
		})
	}
}
