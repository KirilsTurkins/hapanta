package app

import "testing"

func TestValueMethods(t *testing.T) {
	t.Run("abi", testValueABI)
	t.Run("results", testValueResults)
	t.Run("bytes", testValueBytes)
	t.Run("kernels", testValueKernels)
	t.Run("text", testValueText)
	t.Run("dispatch", testValueDispatch)
	t.Run("parameters", testValueParameters)
	t.Run("guarded-calls", testGuardedCalls)
	t.Run("scalar-dyads", testScalarDyads)
	t.Run("typed-leaves", testTypedLeaves)
	t.Run("structural-forms", testStructuralForms)
	t.Run("form-recovery", testFormRecovery)
	t.Run("private-calls", testPrivateCalls)
	t.Run("captured-data", testCapturedData)
	t.Run("captures", testValueCaptures)
	t.Run("closures", testPackedClosures)
	t.Run("environments", testValueEnvironments)
	t.Run("value-registers", testValueRegisters)
	t.Run("forwarded-values", testForwardedValues)
	t.Run("ranges", testValueRanges)
	t.Run("byte-windows", testByteWindows)
	t.Run("join-queries", testJoinQueries)
	t.Run("encoded-joins", testEncodedJoins)
	t.Run("split-queries", testSplitQueries)
	t.Run("ascii-splits", testAsciiSplits)
	t.Run("join-partitions", testJoinPartitions)
	t.Run("index-shifts", testIndexShifts)
	t.Run("ordinals", testValueOrdinals)
	t.Run("guarded-ordinals", testGuardedOrdinals)
	t.Run("inspections", testValueInspections)
	t.Run("classification", testValueClassification)
	t.Run("kind-tests", testValueKinds)
	t.Run("text-choices", testTextChoices)
	t.Run("inline-membership", testInlineMembership)
	t.Run("spelling-cases", testSpellingCases)
	t.Run("byte-slices", testByteSlices)
	t.Run("node-layouts", testNodeLayouts)
	t.Run("membership", testMembershipQueries)
	t.Run("pooled-forms", testPooledForms)
	t.Run("collections", testValueCollections)
	t.Run("zip", testValueZip)
	t.Run("each-selection", testValueEachSelection)
	t.Run("each-positions", testPositionMaps)
	t.Run("updates", testValueUpdates)
	t.Run("record-keys", testValueRecordKeys)
	t.Run("field-offsets", testFieldOffsets)
	t.Run("map-versions", testMapVersions)
	t.Run("integer-order", testValueIntegerOrder)
	t.Run("searches", testValueSearches)
	t.Run("search-positions", testValueSearchOffsets)
	t.Run("edges", testByteEdges)
	t.Run("classes", testByteClasses)
	t.Run("byte-filters", testByteFilters)
	t.Run("byte-transforms", testByteTransforms)
	t.Run("byte-reductions", testByteReductions)
	t.Run("byte-enumeration", testByteEnumeration)
	t.Run("byte-compaction", testByteCompaction)
	t.Run("byte-partitions", testBytePartitions)
	t.Run("mapped-streams", testMappedStreams)
	t.Run("mapped-text", testMappedText)
	t.Run("borrowed-pairs", testBorrowedPairs)
	t.Run("edge-uses", testByteEdgeUses)
	t.Run("groups", testValueGroups)
	t.Run("record-call-groups", testRecordCallGroups)
	t.Run("boxes", testValueBoxes)
	t.Run("ports", testValuePorts)
	t.Run("snapshots", testValueSnapshots)
	t.Run("snapshot-spans", testSnapshotSpans)
	t.Run("batches", testValueBatches)
	t.Run("pure-tails", testPureTails)
	t.Run("word-countdowns", testWordCountdowns)
	t.Run("request-countdowns", testRequestCountdowns)
	t.Run("closed-tails", testClosedTails)
	t.Run("tail-recovery", testTailRecovery)
	t.Run("tail-carries", testTailCarries)
	t.Run("slots", testValueSlots)
	t.Run("reads", testValueReads)
	t.Run("paired-lookups", testPairedLookups)
	t.Run("guarded-probes", testGuardedProbes)
	t.Run("probe-liveness", testProbeLiveness)
	t.Run("scalars", testValueScalars)
	t.Run("literals", testValueLiterals)
	t.Run("vector-literals", testVectorLiterals)
	t.Run("vector-identity", testVectorIdentity)
	t.Run("literal-selectors", testLiteralSelectors)
	t.Run("literal-comparison", testLiteralComparison)
	t.Run("direct", testValueDirect)
	t.Run("repeated-selections", testRepeatedSelections)
	t.Run("machine-calls", testMachineCalls)
	t.Run("wrapper-calls", testWrapperCalls)
	t.Run("storage-returns", testStorageReturns)
	t.Run("result-facts", testResultFacts)
	t.Run("inline", testInlineLeaves)
	t.Run("branch-leaves", testBranchLeaves)
	t.Run("repeated-bindings", testRepeatedBindings)
	t.Run("bound-leaves", testBoundLeaves)
	t.Run("projections", testStaticProjections)
	t.Run("tag-identity", testTagIdentity)
	t.Run("record-identity", testRecordIdentity)
	t.Run("record-literals", testRecordLiterals)
	t.Run("inline-records", testInlineRecords)
	t.Run("wide-records", testWideRecords)
	t.Run("short-keys", testShortKeys)
	t.Run("field-spellings", testFieldSpellings)
	t.Run("field-names", testFieldNames)
	t.Run("record-prefixes", testRecordPrefixes)
	t.Run("guards", testValueGuards)
	t.Run("guarded", testGuardedScalars)
	t.Run("arithmetic", testWordArithmetic)
	t.Run("integer-pairs", testIntegerPairs)
	t.Run("flag-operations", testFlagOperations)
	t.Run("integer-intervals", testIntegerIntervals)
	t.Run("shape-queries", testShapeQueries)
	t.Run("guarded-reads", testGuardedReads)
	t.Run("utf8-size", testUTF8Size)
	t.Run("masks", testValueMasks)
	t.Run("decision-flags", testDecisionFlags)
	t.Run("truth-branches", testTruthBranches)
	t.Run("byte-decisions", testByteDecisions)
	t.Run("requests", testValueRequests)
	t.Run("continuations", testValueContinuations)
	t.Run("shared-recovery", testSharedRecovery)
	t.Run("request-transfers", testRequestTransfers)
	t.Run("request-branches", testRequestBranches)
	t.Run("request-chains", testRequestChains)
	t.Run("checkpoint-captures", testCheckpointCaptures)
	t.Run("recovery-costs", testRecoveryCosts)
	t.Run("argument-returns", testArgumentReturns)
	t.Run("primitive-leaves", testPrimitiveLeaves)
	t.Run("columns", testValueColumns)
	t.Run("reading", testValueReading)
	t.Run("fallback", testValueFallback)
}

func testValueResults(t *testing.T) {
	plan := verifyCells(t, `Change data ←
    delta ← data.delta
    n ← (data.n + delta) × 3
    ⟨n: n, label: (data.label , "!"), changed: n ≠ data.n, below: n < 0⟩
Run task ←
    F ← task.operation
    r ← F task.input
    ⟨value: r.n, word: r.label, both: r.below ∧ r.changed⟩
Make x ← ⟨operation: Change, input: ⟨label: "λ", n: x, delta: 1⟩⟩
May row ←
    ⟨ok: flagValue⟩ ↞ row
    ⟨other: ¬ flagValue⟩
Field x ←
    probe ← x.path ⍙ x.data
    probe.exists : ⟨value: probe.value⟩
    ⟨empty: ⟨⟩⟩
Select x ←
    x ∊ "ready"‿"now"‿"é" : 42
    0
Unary x ← x + 1
Compose a ←
    Work ← a.work
    2 × Work a.input
Over "low" ← 1
Over "high" ← 2
⎕ std.io.console.Print (Run Make ¯3) ≡ ⟨value: ¯6, word: "λ!", both: true⟩
⎕ std.io.console.Print (Run Make 1152921504606846975) ≡ ⟨value: 3458764513820540928, word: "λ!", both: false⟩
⎕ std.io.console.Print (Run Make ¯1152921504606846976) ≡ ⟨value: ¯3458764513820540925, word: "λ!", both: true⟩
⎕ std.io.console.Print (Run Make 18446744073709551625) ≡ ⟨value: 55340232221128654878, word: "λ!", both: false⟩
⎕ std.io.console.Print (May ⟨ok: false⟩) ≡ ⟨other: true⟩
⎕ std.io.console.Print (May ⟨wrong: false⟩) ≡ ⟨wrong: false⟩
⎕ std.io.console.Print (Field ⟨path: "a.b", data: ⟨a: ⟨b: false⟩⟩⟩) ≡ ⟨value: false⟩
⎕ std.io.console.Print (Field ⟨path: "a.b", data: ⟨a: 2⟩⟩) ≡ ⟨empty: ⟨⟩⟩
⎕ std.io.console.Print (Select "é") ≡ 42
⎕ std.io.console.Print (Select "e") ≡ 0
⎕ std.io.console.Print (Compose ⟨work: Unary, input: 5⟩) ≡ 12
⎕ std.io.console.Print (Compose ⟨work: Unary, input: 2‿3⟩) ≡ 6‿8
⎕ std.io.console.Print (Compose ⟨work: Over, input: "low"⟩) ≡ 2
⎕ std.io.console.Print (Compose ⟨work: Over, input: "high"⟩) ≡ 4
`, 14)
	requireText(t, plan, "Change  native temporary values", "Run  native temporary values", "Select  native temporary values")
}

func testValueFallback(t *testing.T) {
	compareFaults(t, `Valid true ← ⟨⟩
BadRanges bytes ←
    left ← u32 ⍸ bytes = 97u8
    right ← u32 ⍸ bytes = 98u8
    ⟨start: left, stop: right⟩ ⊆ bytes
Bad x ←
    x ≡ "0" : (⟨a: 1⟩).b
    x ≡ "1" : ("missing..field" ⍙ ⟨a: 1⟩).exists
    x ≡ "2" : (⊤ x)[3]
    x ≡ "3" : text ⊥ [255u8]
    x ≡ "4" : 255u8 + 1u8
    x ≡ "5" : Valid false
    x ≡ "6" : 9223372036854775807i64 + 1i64
    x ≡ "7" : ⊃ "bad"
    x ≡ "8" : BadRanges b"ba"
    x ≡ "9" : BadRanges b"aabbabbb"
    ↯ "explicit fallback"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 11, "program.hap")
}
