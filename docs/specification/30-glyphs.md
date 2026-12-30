# Glyph index

Look up a symbol, an English reading or a Unicode number. Each rule link leads to the relevant operation. Examples are source fragments and may use names bound by the caller. Paired delimiters share an entry. The 105 entries cover 110 distinct source characters, including the two mathematical form names. The subscript `₂` occurs only in `/₂`.

[Numbers and bases](#numbers-and-bases) · [Comparison and logic](#comparison-and-logic) · [Shape and structure](#shape-and-structure) · [Finding and grouping](#finding-and-grouping) · [Building verbs](#building-verbs) · [Definitions and forms](#definitions-and-forms) · [Punctuation and literals](#punctuation-and-literals)

## Numbers and bases

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `+` | Add | [Arithmetic](08-numbers.md) | `2‿3 + 10` | U+002B |
| `-` | Negate or subtract | [Arithmetic](08-numbers.md) | `- 1‿¯2` | U+002D |
| `×` | Sign or multiply | [Arithmetic](08-numbers.md) | `× ¯3‿0‿4` | U+00D7 |
| `÷` | Reciprocal or divide | [Arithmetic](08-numbers.md) | `÷ 4` | U+00F7 |
| `∣` | Magnitude or residue | [Arithmetic](08-numbers.md) | `∣ ¯7` | U+2223 |
| `⌊` | Floor or minimum | [Arithmetic](08-numbers.md) | `⌊ ¯1.2` | U+230A |
| `⌈` | Ceiling or maximum | [Arithmetic](08-numbers.md) | `⌈ 1.2` | U+2308 |
| `⋆` | Exponential or power | [Arithmetic](08-numbers.md) | `⋆ 0f32` | U+22C6 |
| `√` | Square root | [Arithmetic](08-numbers.md) | `√ 9f32` | U+221A |
| `⍟` | Logarithm | [Arithmetic](08-numbers.md) | `⍟ 1f64` | U+235F |
| `∑` | Single-round sum or sum of products | [Arithmetic](08-numbers.md#single-round-sums-and-products) | `∑ 1f64‿2f64` | U+2211 |
| `!` | Factorial or choose | [Arithmetic](08-numbers.md) | `! 5` | U+0021 |
| `⊤` | Encode | [Encoding](10-encoding.md) | `⊤ 258u16` | U+22A4 |
| `⊥` | Widen or decode | [Encoding](10-encoding.md) | `⊥ 42u8` | U+22A5 |
| `⍕` | Render or pack | [Conversion](08-numbers.md#lossless-representation) | `⍕ 42` | U+2355 |

## Comparison and logic

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `=` | Equal | [Relations](09-comparison.md#element-relations) | `1‿2 = 2` | U+003D |
| `≠` | First or unequal | [First keys](17-search.md#classification-and-grouped-application) / [Relations](09-comparison.md#element-relations) | `≠ 3‿1‿3` | U+2260 |
| `<` | Less | [Relations](09-comparison.md#element-relations) | `2 < 3` | U+003C |
| `≤` | At most | [Relations](09-comparison.md#element-relations) | `2‿3 ≤ 2` | U+2264 |
| `>` | Greater | [Relations](09-comparison.md#element-relations) | `5 > 8` | U+003E |
| `≥` | At least | [Relations](09-comparison.md#element-relations) | `3 ≥ 3` | U+2265 |
| `≡` | Match | [Match](09-comparison.md#whole-value-match) | `[3] ≡ 3` | U+2261 |
| `≢` | Tally or mismatch | [Match](09-comparison.md#whole-value-match) / [Tally](13-arrays.md#coordinates-and-traversal) | `≢ [1‿2 ⋄ 3‿4]` | U+2262 |
| `¬` | Not | [Flags](09-comparison.md#boolean-verbs) | `¬ true‿false` | U+00AC |
| `∧` | And | [Flags](09-comparison.md#boolean-verbs) | `true ∧ false` | U+2227 |
| `∨` | Or | [Flags](09-comparison.md#boolean-verbs) | `true ∨ false` | U+2228 |
| `⊻` | Exclusive or | [Flags](09-comparison.md#boolean-verbs) | `true ⊻ true` | U+22BB |
| `∵` | Bitwise | [Bits](09-comparison.md#fixed-width-bit-operations) | `12u8 ∧∵ 10u8` | U+2235 |

## Shape and structure

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `‿` | Strand | [Construction](13-arrays.md#strands-and-stacks) | `2‿3 × 4` | U+203F |
| `[]` | Stack, index, form | [Brackets](03-grammar.md#paths-labels-and-brackets) | `[7]` | U+005B U+005D |
| `⋄` | Separator | [Construction](13-arrays.md#strands-and-stacks) | `⍴ [1‿2 ⋄ 3‿4]` | U+22C4 |
| `⍴` | Shape or reshape | [Shape](13-arrays.md#generation-and-reshape) | `⍴ 3‿4‿5` | U+2374 |
| `,` | Ravel, join or separate | [Joining](16-structure.md#concatenation-and-columns) | `, [1‿2 ⋄ 3‿4]` | U+002C |
| `⍪` | Column or join columns | [Joining](16-structure.md#concatenation-and-columns) | `⍴ ⍪ 1‿2` | U+236A |
| `⍉` | Transpose or permute | [Permutation](16-structure.md#permutation) | `1‿0 ⍉ matrix` | U+2349 |
| `⌽` | Reverse or rotate | [Rotation](16-structure.md#reversal-and-rotation) | `⌽ 1‿2‿3` | U+233D |
| `↑` | Mix or take | [Assembly](13-arrays.md#split-and-mix) / [Take](16-structure.md#take-and-drop) | `2 ↑ 1‿2‿3` | U+2191 |
| `↓` | Split or drop | [Assembly](13-arrays.md#split-and-mix) / [Drop](16-structure.md#take-and-drop) | `1 ↓ 1‿2‿3` | U+2193 |
| `▽` | Replicate | [Replication](16-structure.md#replication) | `2‿0‿1 ▽ 7‿8‿9` | U+25BD |
| `⊂` | Box or seal | [Enclosure](12-abstraction.md) | `≢ ⊂ 1‿2‿3` | U+2282 |
| `⊃` | Open or unseal | [Enclosure](12-abstraction.md) | `⊃ ⊂ 1‿2‿3` | U+2283 |
| `@` | Axis | [Labels](13-arrays.md#labelling-axes) | `x@[row,col]` | U+0040 |

## Finding and grouping

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `⍳` | Indices or index of | [Lookup](17-search.md#membership-and-first-occurrence) / [Indices](13-arrays.md#generation-and-reshape) | `⍳ 3` | U+2373 |
| `⍸` | Where | [Indices](15-selection.md#materializing-positions) | `⍸ true‿false` | U+2378 |
| `⍷` | Find | [Patterns](17-search.md#pattern-starts-and-cuts) | `b"ab" ⍷ data` | U+2377 |
| `⊆` | Cut | [Patterns](17-search.md#pattern-starts-and-cuts) | `b"," ⊆ data` | U+2286 |
| `∊` | Member | [Lookup](17-search.md#membership-and-first-occurrence) | `3‿4 ∊ 1‿3` | U+220A |
| `∪` | Unique or union | [Sets](17-search.md#stable-set-operations) / [Choices](11-records.md#alternative-forms) | `x ∪ y` | U+222A |
| `∩` | Intersection | [Sets](17-search.md#stable-set-operations) | `x ∩ y` | U+2229 |
| `∖` | Without | [Sets](17-search.md#stable-set-operations) | `3‿2‿3 ∖ [2]` | U+2216 |
| `⍋` | Grade up | [Sorting](17-search.md#grade-and-insertion-boundaries) | `⍋ 4‿1‿4` | U+234B |
| `⍒` | Grade down | [Sorting](17-search.md#grade-and-insertion-boundaries) | `⍒ 4‿1‿4` | U+2352 |
| `⊐` | Classify | [Groups](17-search.md#classification-and-grouped-application) | `⊐ 5‿4‿5‿8` | U+2290 |
| `⊒` | Prior count | [Groups](17-search.md#classification-and-grouped-application) | `⊒ 5‿4‿5‿5` | U+2292 |
| `⊔` | Group | [Groups](17-search.md#classification-and-grouped-application) | `k ⊔ values` | U+2294 |
| `⌸` | By key | [Groups](17-search.md#classification-and-grouped-application) | `k (+/)⌸ values` | U+2338 |

## Building verbs

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `/` | Fold | [Order](21-reduction.md#strict-left-fold-and-scan) | `-/ 20‿5‿2` | U+002F |
| `/₂` | Pairwise fold | [Pairing](21-reduction.md#pairwise-reduction) | `-/₂ 10‿3‿2‿1` | U+002F U+2082 |
| `\` | Scan or escape | [Order](21-reduction.md#strict-left-fold-and-scan) | `+\ 2‿3‿5` | U+005C |
| `¨` | Each | [Cell rank](20-operators.md#each-and-rank) | `{⍵ × ⍵}¨ 2‿3` | U+00A8 |
| `⍤` | Rank | [Cell rank](20-operators.md#each-and-rank) | `(+/)⍤1 a` | U+2364 |
| `⌜` | Outer product | [Products](22-products.md) | `1‿2 ×⌜ 3‿4` | U+231C |
| `.` | Product, path, point | [Products](22-products.md) | `1‿2 +.× 3‿4` | U+002E |
| `⌺` | Windows | [Windows](21-reduction.md#complete-windows) | `Sum⌺3 x` | U+233A |
| `∘` | Compose | [Composition](20-operators.md#composition-fork-and-over) | `⌈∘∣ ¯2.4` | U+2218 |
| `⊸` | Bind left | [Arguments](20-operators.md#short-verbs-and-binding) | `10⊸- 3` | U+22B8 |
| `⟜` | Bind right | [Arguments](20-operators.md#short-verbs-and-binding) | `-⟜3 10` | U+27DC |
| `⍨` | Swap or duplicate | [Composition](20-operators.md#composition-fork-and-over) | `2 -⍨ 7` | U+2368 |
| `⍥` | On both | [Composition](20-operators.md#composition-fork-and-over) | `x +⍥≢ y` | U+2365 |
| `⍣` | Repeat | [Iteration](20-operators.md#fixed-iteration) | `Step⍣3 1` | U+2363 |
| `⊣` | Left | [Composition](20-operators.md#composition-fork-and-over) | `2 ⊣ 9` | U+22A3 |
| `⊢` | Right | [Composition](20-operators.md#composition-fork-and-over) | `2 ⊢ 9` | U+22A2 |
| `⌾` | Under | [Views](15-selection.md#views-and-captured-selectors) | `F⌾_.cost row` | U+233E |
| `⟦⟧` | Fork | [Composition](20-operators.md#composition-fork-and-over) | `⟦⌈/ ⋄ - ⋄ ⌊/⟧ x` | U+27E6 U+27E7 |

## Definitions and forms

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `←` | Define | [Bindings](04-names.md#kinds-of-binding) | `Square x ← x × x` | U+2190 |
| `⇐` | Share a binding | [Bindings](04-names.md#kinds-of-binding) | `Square x ⇐ x × x` | U+21D0 |
| `⍠` | Seal or state | [Seals](12-abstraction.md#declaring-a-seal) / [State](25-concurrency.md#private-state) | `key ← ⍠ ℤ` | U+2360 |
| `⍙` | Fields or probe | [Paths](11-records.md#enumeration-and-optional-access) | `"id" ⍙ row` | U+2359 |
| `∷` | Describe or check | [Conformance](07-type-system.md#describing-checking-and-testing) | `∷3‿4` | U+2237 |
| `⍰` | Inspect or test | [Inspection](07-type-system.md#inspecting-a-description) | `(⍰ x).shape` | U+2370 |
| `⊩` | Bind dimension variables | [Shared checks](07-type-system.md#carrying-dimension-bindings) | `seen ⊩ ⟨value: x, pattern: t⟩` | U+22A9 |
| `ℤ` | Integer | [Domains](08-numbers.md#numeric-domains-and-promotion) | `∷42` | U+2124 |
| `ℚ` | Rational | [Domains](08-numbers.md#numeric-domains-and-promotion) | `∷0.25` | U+211A |
| `·` | Unknown or slot | [Slots](07-type-system.md#element-slots-and-compound-forms) | `x∷·[·]` | U+00B7 |
| `→` | Pure verb form | [Interfaces](23-requests.md#capabilities-and-interfaces) | `ℤ → ℤ` | U+2192 |
| `⇝` | Request form | [Interfaces](23-requests.md#capabilities-and-interfaces) | `text ⇝ reply` | U+21DD |
| `▦` | Prefer GPU | [Placement](18-functions.md#gpu-placement) | `▦(Shade pixels)` | U+25A6 |
| `⎕` | Request | [Performance](23-requests.md#construction-and-performance) | `⎕ Read id` | U+2395 |
| `⍞` | Versioned cell | [Publication](25-concurrency.md#versioned-cells) | `c ← ⎕ ⍞ 0` | U+235E |
| `⊨` | Law or test | [Laws](19-laws.md#attaching-a-result-law) / [Tests](26-error-handling.md#test-declarations) | `Square ℤ ⊨ ℤ` | U+22A8 |
| `↞` | Continue on tag | [Propagation](26-error-handling.md#tag-propagation) | `⟨ok: x⟩ ↞ reply` | U+219E |
| `↯` | Raise a fault | [Faults](26-error-handling.md#raising-and-ordering-faults) | `↯ "bad count"` | U+21AF |
| `∆` | Verb name marker | [Name roles](02-lexical-structure.md#identifiers-and-roles) | `w ∆area h ← w × h` | U+2206 |

## Punctuation and literals

| Glyph | Reading | Rules | Fragment | Unicode |
| --- | --- | --- | --- | --- |
| `()` | Group | [Grouping](05-evaluation-order.md#reading-order) | `(2 × 3) + 4` | U+0028 U+0029 |
| `{}` | Short verb | [Arguments](20-operators.md#short-verbs-and-binding) | `{⍵ + 1} 4` | U+007B U+007D |
| `⍺` | Left argument | [Arguments](20-operators.md#short-verbs-and-binding) | `8 {⍺ - ⍵} 3` | U+237A |
| `⍵` | Right argument | [Arguments](20-operators.md#short-verbs-and-binding) | `{⍵ × ⍵} 4` | U+2375 |
| `⟨⟩` | Record or unit | [Fields](11-records.md#names-and-construction) | `⟨age: 7⟩` | U+27E8 U+27E9 |
| `:` | Field, axis or guard | [Brackets](03-grammar.md#paths-labels-and-brackets) | `ℤ[day:7]` | U+003A |
| `_` | Ignore or focus | [Views](15-selection.md#views-and-captured-selectors) | `_.age` | U+005F |
| `…` | Slice or residual | [Slices](15-selection.md#positions-and-boundaries) / [Residual](18-functions.md#choosing-a-case) | `(4‿5‿6)[0…2]` | U+2026 |
| `¯` | High minus | [Numbers](02-lexical-structure.md#numeric-tokens) | `¯3 + 5` | U+00AF |
| `'` | Character quote | [Quoting](02-lexical-structure.md#quoted-literals) | `∷'A'` | U+0027 |
| `"` | Text quote | [Quoting](02-lexical-structure.md#quoted-literals) | `∷"A"` | U+0022 |
| `⍝` | Comment | [Comments](02-lexical-structure.md#separation-and-comments) | `1 + 2 ⍝ sum` | U+235D |

## Reading compounds

Read adjacent symbols by syntactic role. The following contrasts are useful when transcribing code.

| Source | Reading |
| --- | --- |
| `x[day: 1…4]` | Select three positions. `…rest` in a heading instead binds a residual case. |
| `x@[day]` and `+/@day x` | Label the argument, then use that label to choose a reduction axis. |
| `F/₂` and `F/@2` | Choose a pairwise tree or choose positional axis two. |
| `a +.× b` and `r.total` | The first dot joins verbs. The second selects a field. |
| `⟨ok: x⟩ ↞ ⎕ Fetch id` | Perform one request, then check the reply's single tag. |

## Characters that look alike

The vertical stroke `∣` is U+2223. The set operation `∖` is U+2216 and scan `\` is U+005C. Power uses `⋆`, multiplication `×` and a verb-name marker `∆`. Copy the actual source character. Compatibility normalization can change `ℤ`, `ℚ` and `₂`. The [lexical rules](02-lexical-structure.md) define the remaining distinctions, including `¯` on a literal and `-` as a verb.
