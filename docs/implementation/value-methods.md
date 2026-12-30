# Calls, temporary values and recovery on x64

[Implementation](README.md) · [Native backend](backend.md) · [Runtime ownership](runtime.md#ownership-and-change) · [Inspect an optimization decision](optimizations.md#inspect-a-real-decision)

A reader might find a delimiter, decode a slice and return a record. Allocating a heap object after each step can cost more than scanning the bytes. The compiler can keep those intermediate results in registers or temporary storage while preserving the original equation for recovery.

## Read the plan

The [emitter](../../compiler/x64/values.cpp) starts at the returns of a verified, specialized equation and works backwards. It can generate an additional entry for a supported branch even when another branch needs an operating system request. In `hapanta explain`, `native temporary values` identifies such an entry. The [report](../../compiler/x64/value_report.cpp) counts sites in the generated code. Which sites execute depends on the input.

| Question | Plan detail | Where to look |
| --- | --- | --- |
| Can a call avoid another round of selection? | `direct machine calls` | [Call targets](#choosing-a-call-target) |
| What survives a nested call? | `preserved value registers` | [Value lifetimes](#keeping-values-alive) |
| Can a slice feed the decoder directly? | `fused byte windows` | [Text and byte ranges](#text-and-byte-ranges) |
| Which byte queries share a scan? | `shared byte searches` | [Byte searches and reductions](#byte-searches-and-reductions) |
| Does the method check an index before reading directly? | `guarded ordinal reads` | [Positional reads](#positional-reads-and-short-literals) |
| How can execution continue after an effect? | `request continuations` | [Request recovery](#resuming-after-a-request) |
| Can several replies use one recovery body? | `shared recovery entries` | [Checkpoints](#saving-and-restoring-a-checkpoint) |
| Can a child return a reply without more work? | `terminal request transfers` | [Request transfers](#immediate-requests-and-terminal-transfers) |
| Which restoration costs are known at compile time? | `proved recovery costs` | [Recovery budget](#bounding-recovery-work) |
| Can a loop reuse its frame or compute the answer in one step? | `pure tail loops`, `closed tail series` | [Tail calls](#tail-calls-and-countdowns) |

## Passing values in a word

The [method entry](../../common/value_word.hpp) receives an environment, two arguments and a scratch area in the host’s first four argument registers. The [x64 emitter](../../compiler/x64/value_access.cpp) maps these to working registers at the boundary. Simple leaves can transfer straight to a helper in the platform registers. A word can borrow an aligned value handle, refer to a descriptor or hold a small scalar.

| Representation | What fits |
| --- | --- |
| Signed payload | Exact integers and `i64` in the interval [−2⁶⁰, 2⁶⁰). Distinct tags preserve the type. |
| Unsigned payload | All `u32` values and `u64` below 2⁶⁰. The high bit distinguishes the widths. |
| Literal descriptor | A short byte or text constant can use a [read-only descriptor](../../common/value_node.hpp). The bytes follow it directly, avoiding an absolute pointer relocation. |

Array selection can use either unsigned width as an offset. Arithmetic still requires compatible widths. A result that cannot fit resumes ordinary arithmetic before truncation. A zero word transfers control to the caller for fallback or a scheduled tail call. A tagged `false` is a successful result.

## Choosing a call target

The ordinary selector chooses the outer equation. A nested call can enter a method directly only if its pattern, arity, lifting and result checks are established. Captures use the verified one-based field ordinal in the low half of the layout word. The upper half describes the width of the environment. The [closure builder](../../runtime/values/environment.cpp) projects an indexed environment into this order once. Both permanent and temporary closures then need one indexed word load per capture.

A captured verb with a sole equation can also carry prepared argument checks for a literal flag, a form parameter, a primitive scalar or an unlabelled variable-length vector. Each call checks its actual arguments before using the captured body. A lift, a named or repeated dimension, a result contract or an overloaded choice keeps ordinary dispatch available. The capture retains its original handle for inspection and recovery.

For a pure [byte provider](../../common/byte_pair.hpp) with a second calling convention, the emitter places its descriptor address at the call site. The helper borrows both checked byte vectors and passes the original source location through to any fault. `borrowed byte calls=` counts eligible sites.

When the front end identifies a single unconstrained pure equation, the [plan](../../compiler/x64/value_plan.cpp) distinguishes a closed equation from one that needs its environment or its own verb. A closed call carries the method address directly. For a captured call the runtime also checks the actual closure and supplies its bindings.

Within a straight-line block, repeated calls of the same captured unary or binary equation can [share a binding check](../../compiler/x64/value_reads.hpp). The first invocation saves the verified binding, or zero when selection needs the original helper. Later calls test the slot before loading the environment. Every invocation keeps its own argument values, call charge, result handling and fallback site. Only a successful binding on the same path can supply the depth proof. Branch boundaries, checkpoints and parameter-dependent selection prevent reuse. [Application tests](../../compiler/tests/app/repeated_selections_test.go) cover interleaved verbs, requests and individual failures.

Both calls consume the normal depth budget. The [storage pass](../../compiler/transform/storage.cpp) moves a call’s lexical target with its result when inserting an early release. The cleanup alias keeps the original result number for its consumers. `direct value calls=` includes calls expanded in the caller and checked parameter calls.

For a nonrecursive body that remains separate, [direct entry](../../compiler/x64/value_entry.cpp) can issue a relative call to the emitted symbol. In `Shift row ← Add row.value` a captured `Add` must still carry the expected arity and method pointer. A [binding](../../common/value_binding.hpp) records a [call pattern](../../common/call_pattern.hpp) derived from the actual rule, independently of the compiler’s candidate. A mismatch goes through normal binding selection.

The caller preserves the argument slots and marks the scratch cursor before entering the child. On return it restores the depth and only releases storage that the answer can spare. If a captured body declines, the ordinary call can still use the original arguments and source location. Self references and recursive calls retain the path that installs and restores the current verb. `direct machine calls=` counts sites with this instruction sequence. The counter describes the generated code. The argument determines which path executes.

For `Width data∷u8[·] ← ≢ data` a direct call needs the byte-vector pattern in the live binding, the expected code address and a positional byte descriptor. A labelled vector, a matrix that needs lifting or a fixed length constraint retains full selection. The same check works for a single `ℤ`, a scalar `text` and a form passed to `Inspect ∷shape` or `∷shape Match input`.

For an immediate form, the type tag and its bounds distinguish it from a flag or an empty record. A nonzero aligned handle carries a separate form bit. Reading that bit lets the same check accept a record form or a labelled shape without encoding any of its axes in the call instruction.

For an equation such as `s∷u8 Signed n∷i64`, the [call pattern](../../common/call_pattern.hpp) encodes both scalar tests in one byte. Each side can be `ℤ`, `u8`, `i64` or `flag`. The generated call checks the live rule and both argument words before entering its body.

A flag test accepts only the two truth values. A larger integer or an array on either side keeps the ordinary selector at the call site for precision, frame agreement and lifting. Rules with dedicated vector kernels keep those kernels. The plan reports `guarded scalar dyads=`.

### Indexing literal equations

When a verb has four to 512 distinct monadic literal equations of the same family, the [compiler](../../compiler/x64/literal_index.cpp) can index them by integer or text. It follows the instructions that assemble the verb and sizes the candidate tables from the local L1 data cache. The table stores one-based equation ordinals. Integer keys include the representation tag. Text keys combine the byte count, a short window and the suffix.

The [selector](../../runtime/values/literal_index.cpp) checks at most four candidates against the complete key. Equations that need a body run with their current environment. Changing a verb's equations removes the index from the new list. An earlier captured verb retains its original list. Mixed signatures, duplicate keys and families without a suitable layout retain ordinary selection. A lookup miss keeps the original diagnostic.

If every equation returns an immediate value or an immutable literal without executing any other instruction, the compiler can store one result word per equation after the ordinal table. The combined table must fit the same L1 cache budget. Addresses use relocations to the same pooled objects as the normal method. A nested pure call still checks its input, depth, remaining budget and the complete selected rule. It then reads the matching result directly. A body with a capture, argument read, validation step, possible failure or request keeps the whole family on normal execution. `indexed literal results=` counts entries with this proof.

`indexed literal equations=` reports the number of rules, the key family, reserved slots and maximum probes. The [Go tests](../../compiler/tests/app/literal_index_test.go) cover permuted key order, different captures, Unicode, sparse integers and failures inside the chosen equation.

### Forms and return values

An equation whose entire body returns one of its arguments has a [direct entry](../../compiler/x64/values.cpp). After normal caller checks the x64 leaf copies the argument register and returns. This keeps a nested record in the caller’s scratch region even when the equation is passed as a verb or performed as a request. Typed arguments, lifting and effect checks still use the same dispatch rules. The report lists these entries under `direct argument returns`.

After alias and literal elimination, the [leaf emitter](../../compiler/x64/value_leaf.cpp) can also return a constant directly or transfer control to a single primitive. For `Last a ← a[¯1]`, the caller supplies `a` in a register. The leaf puts it in the primitive’s first argument register and supplies the index. A successful inline check returns directly. A miss restores any needed scratch pointer and jumps to the same helper. A zero result still tells the caller to recover. The plan reports `direct literal returns` or `primitive tail transfers` and zero temporary slots.

The transfer requires a primitive known to make no user calls and an unchanged return value. Captured operands, extra stack arguments, saved request continuations, paired results and further operations retain the ordinary method frame.

A performed call checks whether each argument is concrete. A checked scratch tree can retain that answer for another whole-argument test with the same starting budget. Embedding it as a child still checks the enclosing tree’s depth and visits. If a reply exceeds the publication limits, recovery starts immediately without allocating and discarding the same rejected prefix.

[Form analysis](../../compiler/x64/value_forms.hpp) follows successful type and dimension queries, primitive form literals, immutable aliases and records whose members are proved forms. A type query can establish that a value is a form without establishing a particular rank. A rank, element or kind test folds only with the corresponding fact.

The analysis counts field occurrences and nesting just like the [runtime classifier](../../runtime/values/records.cpp), including shared subrecords. It keeps the original computations of fields that could fail. A proved argument needs no structural test. Its method address, binding, arity and call budget still have to agree. `proved form arguments=` and `folded form inspections=` count the two optimizations.

In an expanded equation, an argument may also be a temporary record of forms, a boxed form or a vector form. For a descriptor, an out-of-line guard asks the same bounded structural classifier used by the selector. Only a definite form resumes inside the expansion. A concrete member, a depth limit or an exhausted visit budget preserves ordinary selection.

`structural form guards=` counts these argument checks in expanded equations. A failed check returns to ordinary selection before spending any of the child’s call budget. `guarded parameter calls=` counts both checked machine calls and checked calls expanded in the caller.

The [layout pass](../../compiler/x64/value_layout.cpp) checks the result of each conditional and final return. When every successful path yields an immediate scalar, the caller can reset the child’s storage directly. If some arms instead construct a fresh record, the result tag distinguishes those arms.

A linked constant also survives a reset. When a method can return either a linked object or a freshly constructed record, the [caller](../../compiler/x64/value_entry.cpp) checks the result tag and its location together. Subtracting the object tag and the scratch base from the result leaves a small aligned offset only for the fresh record. This check depends on the power-of-two scratch capacity and excludes arguments, arbitrary views and captures. The plan reports `mixed record returns` for these sites.

The record keeps its fields and everything they reference. Declining a call always releases that attempt’s temporary allocations. Otherwise a view, a capture or an unproved return path can require the full lifetime check. `direct storage returns=` counts direct entries that can omit that check.

If every step leaves the scratch cursor unchanged, the caller also omits its save and restore. This proof includes failing steps, nested calls and primitive fallbacks. For example, measuring the length of a private join can inspect the pieces without allocating a joined value. A captured call’s alternative dispatch can still allocate. The parent must account for it even when the expected child needs no scratch. `calls without scratch saves=` counts direct entries with this stronger proof.

The same pass records an exact scalar representation when all successful exits agree. For example, if both branches of `Rate` return small integers, `1 + Rate x` can use checked integer arithmetic immediately. A flag vector and a single flag require different handling, so a possible vector mask prevents this proof. A failed operation can still resume ordinary evaluation, including a result too wide for the immediate representation.

| Report entry | Where the result is checked |
| --- | --- |
| `known scalar results` | All exits of a closed direct call agree. The caller needs no tag check. |
| `checked scalar results` | The selected machine entry has one result tag. Alternate dispatch and ordinary completion must verify the returned word before rejoining. A lifted array, a different tag or a decline resumes the caller through its normal recovery path. |
| `merged scalar results` | All incoming values at an inlined branch join agree after projection and alias substitution. |

### Inlining and captured arguments

Take `Count xs ← ≢ xs`, `a Offset b ← a - b` and `Sizes row ← (Count row.left) Offset Count row.right`. The [inlining pass](../../compiler/x64/value_inline.cpp) exposes both lengths to the subtraction. It expands one level of small pure equations. A wrapper can contain up to two direct calls to previously selected nonrecursive pure methods.

The [primitive table](../../compiler/x64/value_calls.cpp) certifies a helper for expansion only when it cannot dispatch to user equations, perform a request or inspect call depth. Examples include byte operations, flag reductions, digit decoding, record probes and text partitions. Selecting an actual user verb still requires the separate call proof. A successful scalar byte AND also carries its byte result tag into the next test.

Each expansion has its own values and branch labels. The caller preserves argument order and charges the call budget only on the selected path. A guard evaluates one arm. Each exit passes its result in `RAX` to a single join, so an untaken arm cannot read a field or raise a fault.

For an unrestricted captured equation the caller checks the binding tag, arity and method address in machine code. A match reads that instance's environment. Ordinary and locally built closures use the original selector with the same method and arity. Recovery after a write resumes in the original checked body.

In `Twice r ← (Offset r.x) + Offset r.y`, both expansions can select the same captured verb. The [read analysis](../../compiler/x64/value_reads.hpp) reuses the first environment only when its selection has succeeded on every path to the second call. It checks verb identity, method address and parameter pattern. Two closures built with different offsets still have separate environments. Each expansion charges one call and verifies its own typed input. A vector in the second field can therefore still trigger lifting.

An inlined branch returns to a private join. Reads available before every return survive the join. Reads confined to one arm stay there. A request checkpoint ends environment reuse because a raw environment pointer is private to the current activation.

| Plan counter | What it counts |
| --- | --- |
| `inlined closed calls`, `inlined captured calls` | Expansions with unrestricted parameters, separated by whether a capture is needed |
| `inlined guarded calls` | Small typed equations such as `Width`. The caller verifies the binding and parameter even when the body ignores the argument. |
| `reused depth checks` | Entries reached only after an equal or stricter call-depth check in the same activation |
| `reused call bindings` | Later direct calls that consult an already checked selector in this block |
| `reused inline environments` | Expanded calls that reuse a previous selection while preserving their own call and argument checks |
| `inlined branching calls` | Expansions in any of the three groups that contain a branch |

Nested calls restore the parent depth. A successful entry can cover the depth test of a later call when every path to it passed that check. A child inside an expanded wrapper needs two levels of headroom. Checking one level is insufficient. A dynamic dispatch that can return along a different path cannot certify the depth. Requests end this proof. Every entry still checks and subtracts from the remaining call budget.

Selecting an inline environment also leaves the scratch cursor unchanged. That includes looking up a durable closure and asking whether a parameter is a form. When the body has the same guarantee, its caller can skip saving the cursor.

The compiler checks which paths can finish after expansion. An unrecognized value returns to the ordinary caller or its latest request checkpoint for selection, lifting and diagnostics.

The [closure analysis](../../compiler/x64/value_closures.hpp) runs after the inliner selects its calls. For a local `Add n ← offset + n` used in two expressions, both calls can read the original `offset` directly. This requires every use of the same declaration to expand in one straight-line region. The compiler checks the lexical body, capture width, slot order and signature.

It recognizes unrestricted monads and dyads, supported cell parameters and the exact wildcard signatures of form parameters. A typed call still needs its argument guard or a proof. Arguments, including any calculation between declaration and use, stay in source order. A value that escapes, spans a request or has even one unexpanded call keeps the closure. `elided closure calls=` counts applications that dispense with construction and lookup.

In `Pass x ← 1 + Large x` the compiler can expand `Pass` and leave `Large` as a separate method. The wrapper consumes its own call budget at entry. The child checks the depth with the wrapper included, then runs with both levels visible. If a binding needs ordinary selection, or the child declines after entry, the helper sees the wrapper’s depth and the original arguments.

Every return restores the parent’s depth before proceeding. No nested method can perform a request through this expansion. `calls inside expansions=` counts retained child calls. The [Go tests](../../compiler/tests/app/value_calls_test.go) cover labelled cells, lifted arrays, deep recursion, and a fault after a write.

### Record projections and helper calls

A one- or two-field constructor used only by `≡` or `≢` can become a [direct comparison](../../compiler/x64/value_records.cpp). Both rows can disappear when their sorted names agree. With one private row, the compiler sends its keys and values directly to the comparator. A field expression that can fail still runs at its original site. A second observer or a recovery checkpoint retains the corresponding row. Look for `direct record comparisons=` in the plan.

The [comparator](../../runtime/values/identity.cpp) walks compact records and boxes in field order, including comparisons with owned inputs. It bounds repeated visits to shared subtrees. An unsupported member or uncertain comparison order resumes ordinary evaluation, preserving faults on verbs and requests. [Tests](../../compiler/tests/app/value_records_test.go) cover early mismatches, forms, named axes, long keys and nested values.

A conditional equation can also yield just the field its caller reads. If all branches of an expanded `Make` produce known records, `(Make n).value` can carry the selected member across the join in the result register. Field counts and optional lookups can similarly return different constants on different branches.

The compiler checks every incoming return and every use, including a request checkpoint, before changing any arm. A missing required field, a second observation or an escaping row keeps the original path. The plan reports `projected branch results=`.

When a caller builds `row ← ⟨name: label, count: n⟩` and asks only for `row.count`, the [record pass](../../compiler/x64/value_records.cpp) can use `n` directly. A known set of distinct names also settles membership, optional lookup and field count. An absent required field still takes the checked path.

The pass removes a constructor only once no branch, grouped operation or recovery entry needs it. The expressions for all fields still run in order, even a fault in `label`. [Record tests](../../compiler/tests/app/value_records_test.go) cover projections before and after a request, Unicode names and updates of earlier immutable versions.

The [primitive table](../../compiler/x64/value_calls.cpp) records which argument registers a helper reads, what it can return and whether it can appear in such a leaf. Unknown operations keep all inputs and supply no result facts. The [ABI test](../../compiler/tests/app/value_abi_test.go) compares the omitted registers against the runtime definitions.

When a pure call needs a general operation such as a sealed map lookup, the [caller](../../runtime/values/continuations.cpp) can retain the two arguments and let the [ordinary callee](../../runtime/core/call.cpp) return its result as a handle. This avoids repeating earlier parsing and checks in the caller. The live verb must have a single wildcard equation with no effects, cell lifting or result law.

A parameter such as `∷shape` also requires the published argument to be a form. Both entries use the same test for that requirement, including when both parameters are descriptors. A concrete value in either position keeps the general selector and its diagnostic. The ordinary entry inherits the caller's depth and source site. A temporary argument that cannot be published forces the original fallback.

For `prefix Decorate¨ words` the [array mapper](../../runtime/values/arrays.cpp) can select a pure equation once across a short positional vector. A concrete primitive scalar can supply either side of a dyadic map. The binding must prove the arity and accept every item from its representation. Text and exact integer vectors carry that proof for the corresponding scalar parameters. A first item alone proves nothing about later cells.

For `Issue¨ rules[positions]` the [grouping pass](../../compiler/x64/value_groups.cpp) can send the source and position vector directly to the mapper. The positions come from `⍸`, optionally followed by a single take or drop. The bracket result must have one consumer, a monadic map immediately after the selection. The position vector itself may have other consumers. The [slice operation](../../runtime/values/text.cpp) can borrow a section of a compact position, unsigned index, exact integer or flag vector without changing its element kind. An oversized take or drop keeps the ordinary semantics.

The mapper checks every position before calling a method. It reads selected items in order and counts fault positions from the output frame. It keeps the usual call budget, result assembly and recovery rules. Unsupported layouts, named axes, empty prototypes and results above 64 items use the ordinary path. The plan reports `maps over positions=`. [Tests](../../compiler/tests/app/selected_each_test.go) cover retained positions, shared gathers, requests, out-of-bounds selectors and faults during a map.

A [shared call frame](../../runtime/values/invocation.hpp) retains the current verb and its depth across the map. Every cell spends its own call budget, gets its own scratch mark, and retains the outermost index for diagnostics. Empty arrays, labelled axes, larger frames and uncertain matches retain the ordinary selection rules. The [mapping tests](../../compiler/tests/app/value_arrays_test.go) cover both scalar positions, nested errors, recursion and a result that exceeds the immediate integer range after a write.

## Keeping values alive

The [layout pass](../../compiler/x64/value_layout.cpp) follows the last use of each value, including any use by a recovery entry. An immediate consumer can read RAX. The pass looks for the next emitted instruction after removing constants, copies and direct capture reads. `forwarded across elided steps=` counts results that need no separate store because these intervening operations disappeared. A join, a tail restart or a captured call that may reload its inputs prevents forwarding. Checkpoints retain their own live slots. The [register allocator](../../compiler/x64/value_registers.cpp) scores each remaining interval by the number of reads plus one write.

For each of RBX, R12 and R13 it finds the highest scoring set of disjoint intervals among the remaining candidates by weighted interval scheduling. Each register must replace at least seven potential memory accesses to justify saving and restoring it. The emitter describes every save in the host’s unwind information. `value register assignments=` counts placements and `preserved value registers=` counts the extra saved registers.

A value read by a grouped operation or a recovery entry must have a stable stack address. This includes each original argument selected by the continuation mask. Other stack values can share a slot after the previous occupant's last use, including a possible call on a failed guard.

A tail restart replaces both live arguments before re-entering the method. The `slots=` count reserves four incoming words, though the prologue omits stores for unused inputs and register arguments that need no stack address. `elided=` counts removed steps. The saved slot numbers in a continuation refer to this final layout.

An immutable capture can stay in its environment until the consuming instruction. A saved request or a grouped constructor still needs a stable slot. When a method reads several captures or calls several helpers, the [emitter](../../compiler/x64/values.cpp) can keep the environment and scratch pointers in registers. Windows uses RSI and RDI. The System V ABI uses those registers for outgoing arguments, so Linux and Intel macOS use R14 and R15 for the saved pointers. The emitter records the saves in the unwind data and restores them on every return. `direct environment reads=` counts captures read at their use sites and `kept registers=` counts these saved pointers.

The [frame layout](../../common/value_space.hpp) gives the emitter and the dispatcher the same call limit, depth and remaining budget. A recursive call can read the current verb directly. An expanded equation checks the depth and the budget before decrementing the remaining count. An unhandled case takes the original path with its diagnostics. `inline frame operations=` counts these operations.

A rank-one literal containing one to 64 compact `ℤ`, `u32`, `flag` or text items can have a permanent read-only descriptor in the local object. Integer words are tagged at compile time. The index vector keeps its unsigned 32-bit elements. Each text item addresses its length-delimited spelling in the original literal, so empty strings and embedded zeros are preserved. The pool key includes the layout and the original bytes. Identical source bytes with different element types remain distinct. The plan reports `pooled vector literals=` after eliminating private lists used only for a membership test. A noncompact integer, larger array or unsupported layout keeps its ordinary entry. Recovery after a request can borrow a pooled descriptor just like a short text literal.

Flag literals require one canonical byte of zero or one per element. A private, unseeded flag reduction or position count can be evaluated during compilation. Two known literal vectors can be compared from their type, length and complete encoding. For dynamic structural comparisons, the [word comparator](../../runtime/values/identity.cpp) compares compact vectors without constructing a new array. Position vectors produced by `⍸` contain exact integers. Explicit `u32 ⍸` results retain their different type, even when both use 32-bit storage. The [vector checks](../../compiler/tests/app/vector_identity_test.go) include named axes, large exact values, nested records, boxes and resuming after an effect.

For a pooled vector the compiler can [fold an extent or a valid constant index](../../compiler/x64/value_literals.cpp), including a negative ordinal counted from the end. A text item points at its existing read-only descriptor. Dynamic indices use a [direct load](../../compiler/x64/value_access.cpp) with one unsigned bounds check on the encoded word. Its scale follows the element layout. A negative, wide or nonordinal input can still use the full bracket operation with the original operands. Only a proven scalar ordinal permits a scalar result assumption on both paths. The plan reports `folded vector observations=` and `indexed literal reads=`. The [application checks](../../compiler/tests/app/vector_literals_test.go) include typed indices, masks, gathers and recovery with a selected word still live.

An anonymous variable-length vector form such as `text[·]` has no length expression to evaluate. The [literal pool](../../compiler/x64/value_literals.cpp) stores the descriptor and its primitive element word together. A record element, a named axis and a computed or fixed length still go through their normal construction and validation. `pooled vector forms=` counts these sites. Publication and request recovery read the same element as an ordinary dimension.

## Combining constructions

For `kind ∊ "text"‿"bytes"` the [grouping pass](../../compiler/x64/value_groups.cpp) can store a private constant list in the object file. The [membership operation](../../runtime/values/membership.cpp) compares short UTF-8 strings as exact words and longer strings by length and contents. Scalar input gives one flag and a vector gives one flag per item.

For up to eight words of 16 bytes each or fewer, the [comparison emitter](../../compiler/x64/value_cases.cpp) can read the original list directly. `inline text membership=` counts these sites. It groups candidates by byte length, reads the input once at the matching width and can branch on the comparison flags directly. An empty word requires only the length check. Owned text, vectors and other representations use the existing membership operation. A vector of one flag still fails a scalar guard.

When the input is solely the kind of a form, the compiler can instead build a bit set using the [kind names](../../common/kind_name.hpp). A spelling that names no kind sets no bit. `packed text choices=` counts constant lists, and `direct kind tests=` includes kind membership. A list used elsewhere keeps its original value.

The [membership planner](../../compiler/x64/value_groups.cpp) can send the result of `∊` directly to an unseeded `∧/`, `∨/`, `⊻/`, a position count, `⍸` or `u32 ⍸`. A static byte classifier gets the first opportunity to lower the expression. The mask must have one use in the same straight-line region. A live recovery input, another observer, a dynamic or narrow index type and any intervening operation that can fail keep the original checks. The plan reports `fused membership queries=`.

For `∧/ keys ∊ names`, the runtime checks the representations of both vectors before it can return at the first missing key. A disjunction can return on the first hit. Parity and counts include every occurrence in the input, even when the vocabulary contains duplicates. An empty parity reduction keeps the ordinary semantics. Positions stay in input order. [Application tests](../../compiler/tests/app/membership_test.go) cover scalar and vector builds, malformed sets, named axes, a request between uses and index overflow.

The [private entry](../../runtime/values/membership.cpp) borrows both text vectors in place. Small inputs use a linear scan. For at least twelve queries against at least sixteen spellings, it can build a bounded table of one-based ordinals in the caller's scratch region. It verifies all text bytes on a candidate hit. More than sixteen probes during insertion, an oversized set or a full scratch region returns control to the ordinary operation. Scalar answers release the table immediately. Bytes use a 256-entry alphabet, flags have two possible keys and short exact integer vectors keep their checked word representation. The [native tests](../../runtime/tests/selection.cpp) check repeated scratch reuse and a sparse result at the storage limit.

The [grouping pass](../../compiler/x64/value_groups.cpp) collects private intermediate joins within a straight-line region. For `prefix , ":" , name , suffix` the method can measure all four spans, reserve one destination and copy each part once. The operation checks for a common representation and preserves leaf order.

In `(⊤ prefix , name , suffix) , payload` the three text fragments already contain their UTF-8 representation. The grouping pass can keep them as separate inputs to the byte join. It records the required kind of each fragment, validates all inputs and reserves one destination for the final bytes. A raw payload can contain any bytes. It never needs a UTF-8 decode. `UTF-8 byte joins=` counts the fused operations. Each removed conversion, text check and intermediate join must belong to this use alone. A label, a call or a checkpoint can end the region. A type mismatch or an oversized result falls back to the original operations and their diagnostics.

For a wide record with unique constant names, the same pass puts the input slots in sorted key order while the original expressions still run in source order. The descriptor and recovery entries both use the assigned slot numbers. `grouped constructions=` counts these combined operations.

For five through 32 distinct static keys, the prefix of a record can stay unbuilt across a direct pure call. The [grouping pass](../../compiler/x64/value_groups.cpp) retains the original calls, argument checks and fallback points. Each field value stays live in a saved slot until the single final construction. A second use of a prefix, a control-flow boundary, dynamic dispatch, an effect or a checkpoint prevents this rewrite. `grouped wide records=` counts wide constructors, including ones whose values need no calls.

A [join observation](../../runtime/values/text.cpp) can avoid the destination entirely. The plan reports `join observations` when only a comparison, leading extent or UTF-8 byte count uses a private join. The compiler gathers up to 16 inputs, including both sides of a comparison. The runtime validates every piece, compares total widths, then walks matching ranges even when chunk boundaries differ. Text is a scalar with leading extent one. Byte-vector identity is scalar, while elementwise equality still produces a vector. Other layouts keep the original operations and diagnostics.

For `found ← "id" ⍙ row`, observing both `found.exists` and `found.value` can use one lookup. The [layout pass](../../compiler/x64/value_layout.cpp) also recognizes a separate check such as `¬ ("id" ⍙ row).exists : 0` followed by `("id" ⍙ row).value`. The selector and record must match after alias substitution, and every path reaching the second read must have performed the first. A request between the original reads blocks this pairing. Literal names up to 32 UTF-8 bytes use the inline field scan on temporary records. Other names and dynamic paths use the same [lookup and path validation](../../runtime/values/records.cpp) as the individual operations.

The [emitter](../../compiler/x64/values.cpp) keeps the flag in the return register and stores the second word directly from R10. The payload’s lifetime begins at the first lookup, including on paths where a guard skips its use. A missing field and a field containing `⟨⟩` agree on the payload but differ on presence. The entire selector is validated at its original site, even when a missing prefix or an untaken arm would hide a bad suffix. `paired record lookups=` counts emitted pairs.

A record with fixed keys and fixed members can go straight into the read-only section. For example, `Defaults input ← ⟨active: true, limit: 32, name: "primary"⟩` can return one address. The [record pool](../../compiler/x64/value_literal_records.cpp) accepts one to 32 fields. It follows aliases to immediate values and other pooled descriptors, including text, vectors, primitive vector forms and nested records. A method can still build a dynamic outer record around a constant child.

Each record stores the sorted key codes, pointers to their complete UTF-8 spellings and the member words. COFF relocations refer to this image’s own immutable data. The pool key includes each spelling, the typed value and the byte offset within a referenced object. Two selections from one text vector can therefore remain distinct. Identical records can share one copy across equations. The plan reports `pooled record literals` for replaced constructions.

The pool charges the complete logical publication cost before sharing a record. If two fields reference one child, both count. A depth or visit excess keeps the ordinary construction. A dynamic parent that uses a pooled child retains its full cost when an alias becomes an address. [Application tests](../../compiler/tests/app/record_literals_test.go) check every supported width, aliases, overlays, an overflow after a write and failure locations.

For a dynamic record with one through four literal field names, the [emitter](../../compiler/x64/value_access.cpp) can initialize the fields and descriptor in place. It checks capacity for the entire record before advancing the cursor. A name of up to seven UTF-8 bytes fits in the key code. A longer name follows its code in the same read-only object. The emitter loads field values into up to four volatile registers. It resolves every key and spelling relative to the same constant base, including unaligned codes after an odd number of bytes. Reading a later key has no data dependency on the length or address of an earlier one. Values keep their source evaluation order. `inline record constructions=` counts both forms.

A [text column](../../runtime/values/rows.cpp) needs just one name lookup for the whole vector. Stacking and concatenation verify that every row has identical fields in sorted order. A slice preserves that order, so the reader can reuse the selected field position on each row.

In `⟨start: lo + 1u32, stop: hi - 1u32⟩ ⊆ data` the pair can be private to the cut. The [grouping pass](../../compiler/x64/value_groups.cpp) then supplies the two vectors directly. It also removes a shift when the scalar is a known `u32`, the shifted vector has a single reader, and no intervening operation could change the order of errors.

A typed byte search returning `u32` positions has a [shared input bound](../../common/byte_reduction.hpp) of 65,536 bytes. Each position is at most 65,535. A private addition by at most 4,294,901,760 therefore cannot overflow. The compiler can fold it into a later cut across an intervening search in the same straight-line region. A guard may already have examined the position list. Its producer still establishes the same bound after a branch, provided no request, call or recovery checkpoint intervenes. The addition and cut must stay together in one region. A subtraction or a larger offset still requires adjacency.

The [range operation](../../runtime/values/segments.cpp) applies each signed offset in 64 bits, checks both unsigned results, then checks the half-open interval against the byte count. Shared shifts keep their arrays. Raw cuts allocate the descriptors for all boxes together, and a following text decode still validates each part. `direct range cuts=` counts removed pairs and `folded index shifts=` counts removed nonzero shifts.

When the complete text result is private to an exact `≡` or `≢` comparison, the same loop can compare the slices directly with a [read-only view](../../runtime/values/spellings.hpp) of an unlabelled text vector. It still checks every interval and UTF-8 sequence after a length or content mismatch. An invalid range or unsupported representation returns to the original equation. The plan reports `direct text range comparisons=` and retains both [offsets](../../common/byte_window.hpp) in the count of removed shifts.

A local function can gather its environment in one operation. For `Add n ← offset + n` the descriptor identifies the slot for `offset`. For several captures it lists slots in the order expected by the local body. The compiler checks that the chain starts empty, fills each ordinal exactly once, stays within one region and has no other readers.

Both parameter patterns of a dyad must be unrestricted. The [runtime](../../runtime/values/entry.cpp) copies up to 32 words into the enclosing invocation. Larger environments and other patterns retain ordinary construction. `packed closure environments=` reports the subset of grouped constructions that build local functions.

### Text and byte ranges

For fixed-width byte cells whose encodings are provably ASCII, both entries use the same [block layout](../../runtime/array/block_text.hpp). Its last row specifies the padding bytes, how many output bytes to discard and any suffix. The temporary method [writes directly](../../runtime/values/bytes.cpp) from a borrowed span into its region.

An oversized result or rejected kernel leaves the original checked path available. [Tests](../../compiler/tests/app/block_text_test.go) cover every input width from one to eight and restore multiple encoded results after a write.

A text split can borrow the delimiter and input directly when the two checked UTF-8 views feed only that split. The [grouping pass](../../compiler/x64/value_groups.cpp) requires a straight-line region with no intervening effects or operations that can fail. The [splitter](../../runtime/values/segments.cpp) validates both spans, using the local AVX2 prefix checker where available. A nonempty valid UTF-8 delimiter starts and ends at scalar boundaries in valid text. A raw byte delimiter still requires validation of each field.

The [segment pass](../../compiler/transform/selection.cpp) recognizes both a direct `text ⊥` decode of an opened piece and a projection of the success field from the checked decoder. Byte input permits a single [filtered cut](../../runtime/array/segments.cpp) with two masks. A malformed span replays the original callback to preserve its fault and position. A direct decode over Unicode scalar words retains its own semantics.

For a [variable byte expansion](../../compiler/transform/expansion.cpp), the compiler can inspect the output for all 256 possible input bytes. If every output is ASCII and the joined result is opened and decoded exactly once, the [runtime](../../runtime/array/expansion.cpp) writes the final string directly. A checked decode keeps its result tag. A direct decode returns plain text. Empty inputs, unexpected shapes and incompatible types take the original operations at their source locations.

A [one-byte literal delimiter](../../compiler/x64/value_partitions.cpp) also permits a single pass over ASCII input when a complete field list is needed. The compiler shares a scanner across all such delimiters in an image, selecting AVX2 or SSE2 from the local CPU profile. The scanner records both equality masks and high bits for each batch of up to 1,024 bytes. Final overlapping lanes contribute once. Shorter than 64 bytes, the splitter compares eight bytes at a time and then individual bytes without reading past the end. Any high bit requires full UTF-8 validation before the list becomes visible. Invalid text or insufficient temporary space discards the partial descriptors and retries the ordinary expression. Dynamic and multibyte delimiters, direct split queries and scalar compilation keep their existing paths.

The compiler can often remove the field vector after expanding a small equation. For example, `edit.with std.text.Join edit.find std.text.Split edit.in` writes the gaps and replacement text into a single output. Matches consume their whole delimiter from left to right. Replacing `aa` by `!` in `aaa` gives `!a`. Adjacent and trailing delimiters preserve empty fields.

| Plan counter | Result |
| --- | --- |
| `direct text splits=` | A list of borrowed text fields. Space is committed only for the descriptors actually written. |
| `ASCII split scans=` | Complete text splits with a one-byte literal delimiter and combined delimiter and high-bit scanning. |
| `direct split counts=` | A field count or an emptiness test. A nonempty delimiter always yields at least one field. |
| `direct split selections=` | A single valid ordinal yields a view of one field. Negative ordinals count from the end. |
| `fused text replacements=` | A private split followed by a text join writes one string. |

A negative index can start at the right edge for a one-byte delimiter, since two occurrences cannot overlap. Longer delimiters retain left-to-right matching. When the delimiter and replacement each occupy one byte, the [code generator](../../compiler/x64/value_partitions.cpp) can lower the whole replacement to a byte map. A lane equal to the delimiter receives the XOR difference between the two bytes. Other lanes receive a zero difference. A 64-byte block uses two AVX2 vectors or four SSE2 vectors. Overlapping the last complete block is safe because input and output are disjoint. Short spans and scalar targets use a scalar copy.

The last three cases require a single consumer in the same straight-line region. A second use, branch, request or recovery input keeps the list. An empty delimiter, invalid input, unsupported index or exhausted scratch region returns to the original checked operation. [Application tests](../../compiler/tests/app/split_queries_test.go) compare against independent Go results, including overlapping candidates, wide indices, masks, and recovery after a write. [Native tests](../../runtime/tests/selection.cpp) check exact capacity and rollback.

The [loop planner](../../compiler/transform/loops/columns.cpp) distinguishes a contiguous window of an input byte vector from a computed vector. If the only loop would copy that window, it leaves the method eligible to lend a checked slice directly. A kernel that also computes other results can still emit the copy. A [private stateful reader](runtime.md) can retain the slice through subsequent messages.

A byte range and its private selection can share a [single operation](../../runtime/values/indexing.cpp). The [planner](../../compiler/x64/value_windows.hpp) also recognizes a text conversion of that range or of one or two consecutive take and drop operations.

It keeps bracket ordinals distinct from exact integer counts and applies both signed counts in source evaluation order. Only private intermediates in one straight-line region can disappear. A check, request or additional observer blocks the combination. The plan reports `fused byte windows`.

For `text ⊥ ⊤ word` the [binary layout pass](../../compiler/transform/binary.cpp) can already have combined the two operations. With an actual scalar text value and the scalar text form as target, the compact entry can reuse the word and the ordinary entry can publish a fresh handle sharing its storage. The plan reports `guarded text round trips`. A fixed-width input such as `65u8` still needs conversion.

When the original bytes come from a direct UTF-8 encoding of text, the interior is already valid. A nonempty span needs only two checks for scalar boundaries. An empty span is valid even between two continuation bytes. The plan reports `UTF-8 boundary checks`. Slices of raw bytes still run the [host-selected UTF-8 check](../../compiler/x64/value_utf8.cpp) on precisely the selected bytes. Invalid bounds, incomplete scalars and unsupported representations resume the ordinary operation with its source location.

A checked text value used only for the adjacent UTF-8 conversion needs one validation. When the only reader immediately asks for the number of bytes, the compiler can read the encoded size from the text descriptor and skip the byte view entirely. `≢ std.text.Utf8 "πλ"` is four.

The size of an owned string goes through the same scalar text check. `direct UTF-8 sizes=` counts the fused reads. A retained byte sequence, a jump or a saved request input prevents this rewrite. Scalar checks on encoded `ℤ`, `i64` and `u8` values can return the word directly on a matching tag. Other words still run the full check.

The [byte-map pass](../../compiler/x64/value_bytes.cpp) can send the output of a total, elementwise octet equation straight to a text consumer. An adjacent, private UTF-8 input view can also disappear. The output needs no validation when every possible output byte is ASCII. For an input that was already text, another sufficient proof is that ASCII stays ASCII and every byte with its high bit set is unchanged.

The compiler tests all 256 entries. A raw byte vector has no such input guarantee. All other outputs still pass through the UTF-8 decoder. The [runtime guard](../../runtime/values/bytes.cpp) checks the selected rule, the native map, the shape and the remaining budget. Look for `byte maps into text` and `proved UTF-8 outputs` in the plan.

The [search pass](../../compiler/x64/value_search.cpp) tracks how code uses the result of `data ⍳ 58u8`. If every use tests for absence or reads `found`, the method can keep a signed offset, including across branches. The [runtime](../../runtime/values/search.hpp) reserves the tagged integer `¯1` for a miss. A null word still means that the operation needs ordinary evaluation. On a miss, an optional read returns the empty record and a required read returns to the checked source site.

The same proof applies to reversed searches, byte predicates and the first match of a byte pattern. Returning the record, capturing it, or saving it across a request preserves its two possible tags. `unboxed searches=` reports the number of eligible producers. The [tests](../../compiler/tests/app/value_offsets_test.go) cover offset zero, misses, competing tags, overlapping patterns and recovery.

### Shape and axis queries

The [grouping pass](../../compiler/x64/value_groups.cpp) can read a dimension or an axis name without building a private intermediate vector. It recognizes `≢ ⍴ x`, `≢ @ x`, `(⍴ x)[i]` and `(@ x)[i]` within one straight-line region. A shared shape vector, a named selector or a request boundary prevents that rewrite. The plan reports `direct shape queries=`.

Rank and axis count are separate. A positional matrix has rank two and zero axis names. A named form retains its rank and names even when a length is unknown. A single unresolved length makes the entire shape a form, so selecting a dimension then uses ordinary evaluation. [Ordinal queries](../../runtime/values/indexing.cpp) normalize negative indices through the same bracket rules as a materialized vector. Masks, gathers and form selectors keep general selection. For a byte matrix, the leading size is its row count. The last dimension comes from its width. [Tests](../../compiler/tests/app/shape_queries_test.go) cover both directions of indexing, named axes, scalar and vector inputs, forms and recovery.

## Scalar tests and descriptor reads

The layout pass proves when both operands have compatible scalar representations. A comparison used only as a guard can contribute its processor condition directly to the branch. For addition and subtraction, removing one of two equal tags leaves the correct result tag and makes signed overflow coincide with the representation boundary.

A comparison may produce either a scalar flag or a vector of flags. If these are the only possible results, a guard checks the descriptor bit and sends even a one-element vector to the ordinary guard. `inline mask guards=` counts those checks. `inline scalar operations=` includes them.

The plan reports `direct comparison branches` when a comparison, any scalar check and any negations lead straight to one decision. On the common path the processor branches on the original comparison, including the final length or byte check of a short literal. On a representation miss the [emitter](../../compiler/x64/values.cpp) calls the primitive, checks for a scalar flag and restores the same branch outcome. If an arm, a request checkpoint or another calculation needs the flag, the compiler keeps the value.

For `(1 ≤ n) ∧ n ≤ 5` the [interval planner](../../compiler/x64/value_intervals.cpp) subtracts the encoded lower bound and compares the unsigned difference with the encoded width. On matching tags a number below the lower bound wraps beyond the width. The same subtraction exposes a mismatched tag in the low bits. The two unsigned widths also require a separate high-bit check. A boxed scalar can retry through the [checked helper](../../runtime/values/scalars.cpp).

The comparisons must use the same immutable input and constant endpoints with the same integer representation. Each comparison must be private to the decision. Swapping the operand order, opening either endpoint or testing the complement with `∨` preserves this rule. The planner closes strict endpoints only after proving the interval is nonempty. It leaves byte masks to the byte planner. Arrays, larger integers and unsupported representations keep the original semantics. `integer interval tests=` counts the fused sites. [Tests](../../compiler/tests/app/integer_intervals_test.go) check branch and value results, full-width endpoints, saved flags, arrays and faults.

A successful length, field count, axis count, shape rank or UTF-8 byte count cannot be negative. For those results, the compiler can read `(0 = n) ∨ n > 64` as a single test for values outside 1 through 64. Two reads of the same count can share the first result when the second read is private to the test and both are in the same straight-line region. A general integer can be negative, so equality to zero does not establish a lower bound there. `proven interval inputs=` counts tests where the representation is already known and the generated code can omit the tag check and its recovery call.

The [decision pass](../../compiler/x64/value_decisions.hpp) reports `direct truth branches` when a guard tests an unknown word, possibly through a chain of negations. An odd number of negations reverses the branch. The fast path accepts only the two exact flag encodings. Other words go through the checked scalar helper, which can read an ordinary value or return to the original expression for diagnosis.

For `x ∧ y`, `x ∨ y` and `¬ y`, the emitter can validate both unknown inputs with one branch. Subtracting the false encoding from a valid flag leaves either zero or the single truth bit. Combining those differences with bitwise OR and clearing the truth bit gives zero only when every input is a flag. The check uses all 64 bits, so a form, unit or ordinary handle cannot pass by sharing the low bits. Known flags need no check and a known mask only needs the descriptor test. The plan reports `guarded flag operations=`.

A conjunction or disjunction used only to decide a branch may feed its condition directly through scalar checks and negations. This keeps both original operand evaluations, including any effects or errors. A vector produced on the slow path still requires a scalar check. The plan reports `direct logical branches=`. [Tests](../../compiler/tests/app/flag_operations_test.go) cover each truth table, comparisons next to logical branches, vector results and a loop whose answer depends on every step.

A call to a single, lexically resolved equation of the form `Accept true ← ⟨⟩` checks a scalar flag and returns unit on success. A false input, a vector or an uncertain form reenters dispatch with the original location.

### Byte searches and reductions

The [partition planner](../../compiler/x64/value_partitions.cpp) groups two to four searches such as `u32 ⍸ x = 0u8` and `⍸ x = 255u8` on the same immutable byte vector. A single AVX2 or SSE2 load serves every comparison. The compiler builds a 64-bit mask per selector from two AVX2 vectors or four SSE2 vectors. The first search must dominate the others, with no intervening request or unknown call. Early returns can discard an unused result. Each output keeps its own index type and order. The [mask consumer](../../runtime/values/partitions.cpp) handles short inputs with a padded local copy and drops overlapping lanes in the final vector. Small buffers use local masks. Larger ones can borrow the unused end of the scratch region until the positions are packed. If the masks and positions would overlap, a bounded counting pass lets the entire region hold results. Scalar targets, narrowing index types, named axes, oversized inputs and insufficient space keep the ordinary semantics. `shared byte searches=` counts grouped position queries. The [differential checks](../../compiler/tests/app/byte_partitions_test.go) compare every returned position and exercise recovery after a committed request.

A [byte guard](../../compiler/x64/value_bytes.cpp) can combine comparisons, membership, negation, conjunction and disjunction on the same input. It evaluates the expression for each of the 256 possible bytes at compile time. If one masked interval reproduces every answer, `byte range guards` counts the interval test. A branch that asks whether all masked bits are zero, or whether one bit is set, can test the tagged input directly. The plan reports `direct bit tests=`. Other intervals use wrapping subtraction and unsigned comparison. An irregular set uses a bit test in a 32-byte constant, counted by `byte set guards`. The method checks the input once. Shared masks, separate inputs and intervening calls keep the original operations. A vector still reaches its original non-scalar diagnostic.

For a concrete byte and byte constant, `∧∵`, `∨∵`, `⊻∵` and `¬∵` transform each bit independently. The [compiler](../../compiler/x64/value_bits.hpp) represents a chain as `(x AND keep) XOR flip`. It works backward from the comparison, computing which original bytes satisfy the final predicate. For example, `≢ ⍸ (bytes ∧∵ 15u8) = 3u8` needs only a count of the original bytes with a low nibble equal to three. No masked vector or positions are allocated on this path.

A captured byte predicate can share a [selector proof](../../runtime/values/bytes.cpp) with its generic caller. The [binding](../../runtime/values/environment.cpp) keeps the original verb and the kernel for one pure scalar u8 rule with one input and one predicate output per element. A stream still checks the exact kernel, depth, remaining budget and a nonempty vector of at most 16,384 bytes. A successful check charges one call. Passing the verb elsewhere retains the original scalar and vector dispatch. The [x64 entry](../../compiler/x64/value_entry.cpp) can check this prepared binding directly. A borrowed handle or different representation keeps the original selector and guarded call. The plan reports `inline predicate entries` for these sites.

The same rule applies to literal membership, flag arrays, reductions, first-match queries, position vectors and selected bytes. It examines up to eight private bit operations in a single region. An observable intermediate remains live. Matching a placeholder threshold in two different generated predicates never licenses a shared equality search. A non-byte input, labelled vector or unexpected rank goes through the original checked path. [Tests](../../compiler/tests/app/byte_transforms_test.go) compare every byte, empty arrays and partial blocks to an independent oracle.

For a byte count, parity, any, all or a search for the first true or false cell, the [x64 emitter](../../compiler/x64/byte_reductions.cpp) can scan the whole span in one call. It prepares the threshold or lookup table once. Counts and parity use AVX2 and hardware population count together. Searches can use SSE2 alone. A search stops at the first qualifying lane and uses the input length as the miss value. A final unaligned vector ends exactly at the end of the borrowed input.

A private byte predicate immediately consumed by a reduction, enumeration or selection can share the consumer’s positional byte check. An intervening calculation keeps the check at the first observation. The plan reports `separate byte stream checks=` for these retained checks. A captured verb still checks its live binding. Short reductions reuse the validated span in the [byte helpers](../../runtime/values/bytes.cpp). Its already counted low lanes are discarded. For a search, these lanes have already failed. The [runtime](../../runtime/values/bytes.cpp) keeps the short mask path below 32 bytes, including the empty parity fault. The transient path still declines spans over 65,536 bytes. The [test corpus](../../compiler/tests/app/byte_reductions_test.go) checks the first hit at every offset, overlapping tails, capacity limits and both comparison directions.

With AVX2 and hardware population count, a single unshared `⍸` or `u32 ⍸` query can [write positions in order](../../compiler/x64/byte_reductions.cpp). A sparse block writes one set bit at a time. A dense block uses the [same table of selected lanes](../../compiler/x64/compact_lanes.hpp) as a numeric filter. A full store is legal only while 32 output slots remain. Otherwise each write checks the limit. The caller retains only the used prefix, or rolls back on exhaustion. The [application tests](../../compiler/tests/app/byte_enumerate_test.go) cover every eight-bit selection mask at each offset and compare every returned ordinal.

### Decoding digits and checking arithmetic

For a radix between 2 and 256, the [integer decoder](../../compiler/x64/value_digits.cpp) can read a positional byte vector without a temporary digit array. A fixed byte offset such as `48u8` in `10 ⊥ digits - 48u8` becomes part of the range check. The largest possible digit is the smaller of the radix minus one and 255 minus the offset. The [width proof](../../compiler/x64/value_digits.hpp) applies the recurrence to that digit at compile time. Every prefix within the resulting length fits the private integer representation. For decimal ASCII this covers up to 18 digits.

The generated loop reads exactly the input length, checks every digit and accumulates with a constant multiplier. For up to 32 bytes, the decoder can first check that all bytes beyond the proved width at the front equal the digit offset. These leading zeroes leave the initial accumulator unchanged, so the suffix uses the same width proof. A nonzero excess digit, a longer input, an unexpected representation or a failed standalone digit check reaches the existing helper with the original operands. Ordinary replay still handles arbitrary precision and reports a subtraction failure before a later radix check. `inline radix decoders=` counts these sites. [Tests](../../compiler/tests/app/compact_digits_test.go) compare the answers with independent arbitrary-precision arithmetic and check error precedence after an effect.

When a private guard validates a vector before decoding it, the [radix check](../../compiler/x64/value_digit_checks.cpp) compares its full 256-byte truth table with the decoder’s range. The accepted arm must read the same vector, and no other reader or checkpoint can need the original flag. On short, valid input the query computes the integer during validation. An integer always denotes acceptance. A byte outside the accepted range decides the rejecting flag immediately, including when a negation reverses the branch. Empty queries, unproved representations and lengths outside the proof use the original predicate and can still use the original decoder on the success arm. This preserves the source’s rejection value and diagnostics. The plan reports `fused radix checks=`. [Differential tests](../../compiler/tests/app/digit_checks_test.go) cover both guard polarities, one-byte changes to the accepted range, shared flags, separate inputs and committed effects.

Multiplication decodes one operand and clears the tag on the other. The signed product still contains the factor of eight, so a single overflow test also detects a result that needs a larger representation. A byte calculation checks the encoded result against 255 with an unsigned comparison, catching negative differences too. A successful byte reduction can establish the representation of its final byte or `i64` accumulator. A scan still returns an array and supplies no such proof.

An operation with only one known scalar operand can use a [guarded instruction sequence](../../compiler/x64/value_access.cpp). For example, `x > 12` can compare a tagged integer directly. An array, large integer or handle branches to the original helper with both arguments intact. Addition, subtraction, multiplication, minimum and maximum can use the same test. `guarded arithmetic=` counts these sites. Both paths rejoin after the operation, so the caller can still receive a vector.

When both inputs are dynamic, `guarded primitive pairs=` counts sites that combine their tags into one six-bit selector. A register bit test admits matching compact ℤ, i64 and u8 pairs for ordering and arithmetic. Identity can compare any two fully encoded primitives, including different kinds. Signed overflow or a byte result outside 0 through 255 takes the existing recovery path. Arrays, full handles and unsupported type combinations still use the original helper. The [pair tests](../../compiler/tests/app/integer_pairs_test.go) check both operand orders, branch conditions, array results and recovery after an effect.

A range failure resumes ordinary evaluation at the applicable recovery point. Strict identity can compare a known immediate with any other tagged word. A handle may contain the same scalar and still needs the ordinary test. `guarded scalar operations=` counts these sites. [Code generation tests](../../compiler/tests/app/value_codegen_test.go) exercise both operand orders, vectors, integer widths and a comparison after a write.

### Reading extents and record fields

For a branch such as `0 = ≢ rows : empty` or `(≢ rows) ≠ 0 : first`, the [decision pass](../../compiler/x64/value_decisions.hpp) can use the zero flag from the leading extent comparison directly. The plan reports `direct extent branches`. A matrix with three rows and zero columns still has leading extent three. The full length helper handles scalars and unfamiliar layouts, and the same branch tests its result. An additional use or a saved value requires an ordinary result.

A [shared layout](../../common/value_node.hpp) specifies which descriptors carry a leading extent. The generated code checks the word tag before following a pointer, then tests the layout before reading a length, opening a box or counting fields. A text descriptor carries a byte count and still denotes a scalar. A record’s field count is distinct from its leading extent. A [field](../../common/value_field.hpp) stores a name of at most seven UTF-8 bytes together with its length in one word. An ordinary name and a computed name use the same encoding.

The [record pass](../../compiler/transform/record_values.hpp) resolves a computed name such as `reply.("content-type")` if its definition is a scalar text literal and the [field name is valid](../../common/names.hpp). A read or a focus then has the same known key as an ordinary field. The key stays available wherever the program also uses it as data.

For a record under construction the pass checks the whole chain before changing any entry. Every key must be known, valid and distinct, and each intermediate record must be private. A mixed or duplicate chain retains its checks in evaluation order. The plan reports `constant field names=` for resolved uses. [Tests](../../compiler/tests/app/record_access_test.go) cover unusual names, duplicate and invalid keys, labelled columns, updates and resumption after a request.

When a method reads several required fields from the same immutable input, the [compiler](../../compiler/x64/value_reads.hpp) uses their sorted order to choose a starting slot. An earlier successful read counts only if it ran on every path to this point. A later key can influence an earlier read within one straight-line block. Keys behind an untaken branch stay out of the estimate. Presence tests and optional reads do not establish that a key exists.

For `x.a + x.c`, the search for `c` can start at slot one. In `⟨a: 1, b: 2, c: 3⟩` that slot holds `b`, so the [generated loop](../../compiler/x64/value_access.cpp) continues forward to `c`. It checks the bounds before advancing the pointer and verifies the entire key. Short records start at the first field. If the suffix runs out, the full lookup retries with the original record, key and failure location. The plan reports `guarded field offsets`. [Tests](../../compiler/tests/app/value_records_test.go) cover extra keys, disjoint branches, early returns, large offsets and recovery after a request.

For an unpredicted short name the emitter compares the first key directly. On a miss it counts down the remaining fields before advancing to each key. A missing optional field yields the empty record, a presence test yields false, and a required read returns to the ordinary diagnostic path. A failed representation guard preserves both argument registers for the full operation.

For names of 8 to 32 bytes, the scan first checks the length. It then compares the complete spelling, continuing to the next field on a mismatch. A scalar load covers eight bytes. At lengths of 16 to 32 bytes the SSE2 path compares the first and last 16 bytes against aligned constants, using one comparison at exactly 16. The loads may overlap but stay inside the name. The scalar mode uses only word comparisons. Longer names keep the runtime lookup. `guarded long field reads=` and `SSE2 field reads=` count emitted lookups, including one for a paired presence and value probe. The [Go tests](../../compiler/tests/app/value_records_test.go) vary equal-length names one byte at a time and check both field order and fault locations.

### Positional reads and short literals

Inside a single compact method the [layout pass](../../compiler/x64/value_views.hpp) tracks successful producers in addition to scalar tags. A split has at least one field. An enumeration of field names can be empty. Both store text items. A checked ordinal into either list yields a text descriptor. A byte conversion or a fused join of encoded fragments yields a byte vector. These facts let the emitter omit repeated type tests on reads, comparisons and size queries. Only the first and last fields of a full split are guaranteed to exist without a bounds check.

For example, after `parts ← "/" std.text.Split path`, `parts[0] ≡ "api"` can read the first descriptor and compare its length and bytes. An empty path yields one empty field. `parts[1]` still needs its index check. The plan reports `proved node layouts=`. The [tests](../../compiler/tests/app/node_layouts_test.go) include invalid ordinals and fields used across requests. Captured calls and alternative exits keep their checks. A no-op replacement can return an owned argument, so its result also keeps the ordinary checks.

A successful byte stream check proves a weaker fact. A later [radix reduction](../../compiler/x64/value_digits.cpp) can receive either a byte descriptor or an owned vector. It tests the low bit to send handles to the regular helper. The plan reports `validated byte spans=` for that split. A known descriptor needs neither representation check. Both paths retain the length, digit and overflow checks.

When a positional index is already an exact integer, a byte or a compact signed 64-bit value, the [access emitter](../../compiler/x64/value_access.cpp) can read a text item or a byte directly. It checks bounds before reading array storage. Short negative constants subtract from the length with an underflow check. The original selector handles a dynamic negative index, a label, a vector of positions or an ordinary handle. `guarded ordinal reads=` gives the number of these sites, which also contribute to `guarded value reads=`.

[Positional selection](../../runtime/values/indexing.cpp) normalizes a negative ordinal against the selected axis before accessing the element. Exact integers and the supported fixed widths share this check. The element retains its original kind and an enclosing box stays closed. A range, a flag mask and a gather of positions follow separate rules. A named selector still goes through checked axis resolution.

For `rows[i].code` the [selection pass](../../compiler/transform/selection.cpp) preserves the locations of both the brackets and the field access. A compact method can read that field from a temporary row, a stored record or the corresponding column of a table. It validates a scalar ordinal against the source before reading the field. A missing field, a failed ordinal check or an unsupported layout resumes the full operation at the original sites. `indexed field reads=` counts these operations. The [column tests](../../compiler/tests/app/table_columns_test.go) also cover a field of a mapped result and a selection after a request.

For `name ≡ "ready"` the literal pool supplies the descriptor, byte count and data. A [comparison](../../compiler/x64/value_access.cpp) with a text or byte literal up to 16 bytes checks kind and size first. One machine load per operand at a native width or two overlapping loads at other widths cover every byte. Zero length needs no data access.

`short literal comparisons=` counts these sites. A sole comparison of `(⍰ x).kind` with a known text spelling can instead compare the kind directly. The compiler and runtime share [the same names](../../common/kind_name.hpp). A second user of the name still gets the text. `direct kind tests=` reports the fused tests.

A [byte slice comparison](../../compiler/x64/value_byte_matches.cpp) can inspect the beginning or end of the source directly. For example, `((4 ⌊ ≢ raw) ↑ raw) ≡ b"GET "` is false for fewer than four bytes. In `(4 ↑ raw) ≡ b"GET "` the same input must still report a bounds fault. The code checks the full width before loading any byte. It does the same for negative counts measured from the end. The literal must be 1 through 16 bytes long and its size must equal the magnitude of the fixed count or the limit of the clamped count.

A private `raw ← ⊤ textValue` lets the comparison read the original UTF-8 bytes, including when a boundary cuts through a multi-byte character. The length in the clamp must come from the same byte vector. A character count cannot substitute for a byte count. Shared encodings remain available, and the [runtime helper](../../runtime/values/text.cpp) handles owned storage or declines for ordinary evaluation. Look for `direct byte slice comparisons=` in the plan.

Several guards can compare one immutable value with short text or byte literals. The [case planner](../../compiler/x64/value_cases.cpp) follows the unequal edge from each private comparison. It stops at another operation, a different subject or a change between text and bytes. The result of each comparison must be used only for that decision.

For example, consider the three paths `"/v1/session"`, `"/v1/summary"` and `"/v1/tickets"`. Each has eleven UTF-8 bytes. The compiled method checks the input kind and length once, loads bytes 0 through 7 and 3 through 10, and compares both words with each candidate. Other lengths use their own group. A zero length reads no payload. Equal-length candidates keep source order, including duplicates. A different representation still executes the original comparisons and can decline normally.

`shared spelling tests=` counts the guards served by these groups. The [application tests](../../compiler/tests/app/spelling_cases_test.go) vary every mismatch position through 16 bytes, exercise mixed inputs and check which branches perform requests or report a fault.

### Updating records and reusing reads

A private field update such as `{⍵ + 1}⌾_.count state` can [read and replace the field](../../compiler/x64/value_groups.cpp) without constructing a path object. The proof requires a single literal field, no escaping view, the same source at the read and update, and no intervening request.

The callback remains between the read and the update. A different key form, indexed path or failing callback preserves the general path. Opening a sealed value through the word convention uses the [same nominal identity check](../../runtime/core/seal.cpp) as the ordinary call.

An immutable input keeps its value across a request. The layout pass can share an earlier read of the same field, form, extent or indexed element when the operation and all inputs match. At a join it discards reads that a jump could have skipped. This keeps `xs[0]` behind an empty check and lets two reads of the original record share a result even when a new record is built in between. A continuation still saves everything the ordinary suffix needs. Look for `reused value reads=` in `explain`.

The grouping pass also recognizes a single-use type query compared with a scalar primitive form. For `text ≡ ∷ input`, a vector fails immediately and a scalar needs only its kind. A query used elsewhere keeps its description, including the field names, axis labels and lengths of compound forms.

A single-field overlay `row ∪ ⟨(key): value⟩` can insert or replace a member directly in a fresh sorted layout. The method retains the original row and preserves the form rules of `∪`. The report counts `scalar form tests=` and `single field overlays=`.

## Resuming after a request

The [runtime boundary](../../runtime/values/entry.cpp) publishes only the selected result. A pure equation can decline on an unsupported path, integer overflow or exhausted scratch space. The ordinary body then executes with the original arguments. Debugging and `--no-opt` keep the ordinary entry.

Consider two reads followed by an addition that needs an arbitrary precision integer. Starting over would read two more records. The [continuation pass](../../compiler/x64/continuations.cpp) finds the live values and the next instruction after each eligible read. The reply's unique value number identifies that point, even when two requests have the same source location. Before each read the runtime checks that it can restore the live values. After each successful read it saves the reply and replaces the previous recovery point. If the addition overflows the small integer representation, ordinary evaluation resumes after the second read. Neither read repeats.

The [x64 emitter](../../compiler/x64/application.cpp) emits one recovery body per equation. Each entry restores its live values into the ordinary frame and jumps to the next instruction on that path. Paths that meet share the rest of the generated code. The amount of recovery code grows with the reachable instructions and the values to restore at each entry. A long straight-line handler needs just one copy of its remaining instructions.

### Saving and restoring a checkpoint

Each active invocation owns one fixed-size checkpoint. Before a child starts, the caller checks the cost of restoring its live words. The child cannot change the suspended caller’s slots. Only a successful reply replaces the checkpoint, with no allocation or second validation after the effect. A decline leaves the previous reply and its live values intact.

A checkpoint can retain up to 31 live locals, in addition to the reply and the original arguments. The [descriptor](../../common/request_checkpoint.hpp) gives the argument mask, number of saved slots, reply number, slot indices and lexical capture ordinals. Only slot indices change during register allocation. The executing rule pins its environment and self binding, so a successful request need only save the dynamic values.

If execution must resume, the [runtime](../../runtime/values/continuations.cpp) gives each restored value its own handle. Every deferred capture counts toward the [recovery budget](#bounding-recovery-work). At a cleanup immediately following a request, the reply and its alias receive that same handle. The resumed entry skips this cleanup because it owns no copies of the consumed arguments. A later request reached from this entry still performs its normal cleanup.

`hapanta explain` reports `request continuations`, `shared recovery entries` for equations with multiple entries and `deferred capture restores`. The [request tests](../../compiler/tests/app/value_requests_test.go) force recovery at every position in a 34-request chain and check the effects, results and fault locations.

### Immediate requests and terminal transfers

[Captured procedures](../../runtime/values/environment.cpp) also retain the distinction between constructing a request and performing it. A known effectful equation still enters the request scope and checks its arguments before it can run.

When a request is constructed and immediately performed once, the [request pass](../../compiler/transform/requests.cpp) can replace the pair by `hp_call_now` or `hp_io_now`. The latter covers console reads, writes and process arguments. It checks concrete input at the creation site and the write scope at the performance site.

A nested request can share the caller’s scratch region and skip a separate checkpoint if its [plan](../../compiler/x64/value_requests.cpp) proves one of two cases. A calculation can branch and return through several pure exits. A terminal transfer must return a child reply immediately on every successful arm. A true-only assertion can consume a call from the usual depth budget without invoking another verb. The planner excludes mixed exits, recursive calls, unproved user calls, continuations and post-request work. The original selector still checks the signature, arguments and depth. Pending transfers may decline before the child commits. `request calculations` and `terminal request transfers` report the two cases. [Branch tests](../../compiler/tests/app/request_branches_test.go) cover both arms, stateful calls and exact faults.

For example, consider these definitions.

```hapanta
⎕ client Send message ←
    Push ← client.action
    ⎕ Push message

⎕ client Submit message ← ⎕ client Send message
```

The plan reports `unchanged request arguments` for `Submit`. If both signatures take the same number of unconstrained arguments, the [binding pass](../../runtime/values/environment.cpp) can follow an immutable capture to its destination. A chain retains its original owners and the last request site. The [dispatcher](../../runtime/values/entry.cpp) charges every skipped call and falls back to individual calls near the depth or call limit. A swap, a new value or a typed parameter requires its own selection. The dynamic lookup of `client.action` still happens on each call.

A stored console read retains its description and consumes one line each time it is performed. [Console tests](../../compiler/tests/app/immediate_test.go) cover repeated reads, a later arithmetic fallback and the exact location of an end-of-input fault.

### Bounding recovery work

Checking a saved tree costs one visit per occurrence, up to [128 visits and 16 levels below the root](../../common/recovery_cost.hpp). Repeating a subtree in two fields charges it twice. The [layout pass](../../compiler/x64/value_layout.cpp) can compute that cost for short records whose members are known and write it into the descriptor as part of the existing header store. The report calls these `proved recovery costs`.

For a dynamic tree the [publication check](../../runtime/values/publication.cpp) records a successful traversal on an immutable composite in this thread’s live scratch space. It saves both the visit count and the maximum relative depth. The next check charges the entire count and verifies the depth at the new location. Empty array witnesses count, read-only literals stay untouched, and an appendable record keeps its private link. [Boundary tests](../../runtime/tests/recovery.cpp) compare both checks with actual publication, including reuse of released storage.

### Reusing arguments after a request

A request at the end of an equation can instead forward owned arguments and return the result directly. [Differential tests](../../compiler/tests/app/value_methods_test.go) check the visible writes, fault locations, nested captures, escaping verbs, lifted calls and size limits.

After a successful request the next pair of arguments can replace the last recovery point when both can be restored and any younger descriptors can be moved safely. The loop then reuses the region. A decline before another effect [resumes at that tail call](../../runtime/values/continuations.cpp), preserving both source locations and leaving earlier effects intact.

Recycling keeps the remaining call budget. When an argument cannot be moved or the budget runs low, the tail dispatcher can take both arguments and start a fresh invocation. If that handoff fails, the saved suffix still owns the restart. A pure decline keeps the ordinary loop to bound repeated work.

### Private stateful verbs

A [private stateful verb](../../runtime/core/stateful.cpp) created with `seed ⍠ Step` can stay in a compiled equation. The plan reports `private state constructors`. The constructor owns its seed and verb before returning. The [runtime snapshot](runtime.md#state-snapshots) keeps the current state alive while a reply borrows it. A single pure dyad can borrow the state and message directly and return a recoverable record. If it produces a delayed request, ordinary dispatch performs that request once. An effectful step keeps its existing request checkpoint. [Application tests](../../compiler/tests/app/stateful_test.go) cover both paths and recovery after a committed update.

## Tail calls and countdowns

A pure tail call to an untyped equation can reuse the method’s entry storage. The [generated frame](../../compiler/x64/values.cpp) records its original scratch position before the first iteration. The [tail check](../../runtime/values/entry.cpp) verifies the live single equation, verb identity and arity. It reuses that decision only within this invocation.

At a back edge only the two new arguments can carry younger data. If neither refers to a descriptor in this invocation’s scratch region, the loop releases the entire suffix. Older arguments, captures and the caller’s recovery point stay intact. Every iteration still spends one call and polls for cancellation. The plan reports `pure tail loops`.

An eligible countdown has two compiled entries. For a pure, untyped equation, the word entry checks the original count once. A nonnegative exact integer that fits the remaining call budget can use the regular back edge and the same storage check as other pure loops.

The body can still inspect the index, return early or decline. The ordinary entry keeps the [counted loop](../../compiler/transform/cycles.cpp) for large inputs and general values. More specific indexed update kernels keep priority. The plan reports `bounded word countdowns`.

A performed countdown checks the active rule before entering the loop. It must be the sole untyped request equation of the expected arity. Each request still commits a recovery point, and each back edge checks its arguments and call budget. An unsupported iteration can therefore resume after the last completed effect. Look for `bounded request countdowns` in the plan.

For a single pure dyad the [series check](../../compiler/x64/value_series.hpp) can replace all iterations with one operation. It requires a zero test, a direct return of the accumulator, a unit decrement and exactly one update. Adding a constant `k` contributes `n × k`.

Adding the descending count contributes `n × (n + 1) ÷ 2`. Subtraction reverses the sign. Dropping a constant prefix or suffix from a positional byte vector needs one checked slice. Dropping successive prefixes of lengths `n`, `n - 1` through `1` uses the triangular sum as the cut point. Either argument can hold the count.

The plan reports `closed tail series`. The [word entry](../../runtime/values/entry.cpp) verifies the live equation and an exact nonnegative count. Zero preserves the original state. A nonempty series uses one call credit. Checked arithmetic and monotonicity prove all intermediate integers fit. Excessive drops, other forms, large results and active cancellation polling keep the original loop and its source sites.

HAC sets the scratch threshold for pure and request loops at a quarter of the reported L1 data cache, bounded between 8 and 32 KiB. The plan reports `tail scratch bytes` for back edges that can move arguments. Pure edges carrying only incoming arguments, captures, arithmetic results or immediate scalars keep the shorter check. It still retains the storage of a young integer vector. At the threshold the [carry check](../../runtime/values/carry.cpp) stages both arguments before it reclaims any storage.

It can move text, byte and flag views over older data, and records of at most eight fields containing older values or such views. It rebuilds short keys from their packed bytes, checks the lifetime of long keys, and drops optional projection and append links. The worst case fits in half the smallest batch. If either operand needs other temporary data, the pure loop keeps the original region intact.

## Verify a change

The four CTest groups selected by `ctest -R '^value_methods[.]'` divide the [value method tests](../../compiler/tests/app/value_methods_test.go) by the first character of each subtest name. A final group includes every name outside the first three ranges. Run all four to cover the full suite.

Run the [value method tests](../../compiler/tests/app/value_methods_test.go) with a test-enabled compiler. For a focused check, start in `compiler/tests/app` and select the subtests for the changed path. This example uses the default Release build.

```powershell
$hap = (Get-Command hapanta).Source
go test -count=1 -run '^TestValueMethods$/^(guarded-calls|byte-windows|closed-tails)$' . -args -compiler $hap
```

The [call tests](../../compiler/tests/app/value_calls_test.go) exercise accepted and rejected bindings. The [window tests](../../compiler/tests/app/value_byte_slices_test.go) cover UTF-8 boundaries and faults. The [tail tests](../../compiler/tests/app/value_tail_test.go) compare loop results and verify the corresponding plan entries.

For changes to request handling, replace the subtest names in the command above with the group that exercises the affected boundary.

| Boundary | `TestValueMethods` subtests | What to verify |
| --- | --- | --- |
| Resume after a committed effect | `continuations`, `shared-recovery`, `request-chains` | Each effect occurs once and a later fault keeps its source location. |
| Return through a child | `request-transfers`, `request-branches` | Both branches select the right target and a declined transfer preserves the caller. |
| Restore live values | `checkpoint-captures`, `recovery-costs` | Check lexical captures and compare the reported cost with [runtime publication](../../runtime/tests/recovery.cpp). |
| Keep state across steps | `snapshots`, `snapshot-spans` | Check that earlier replies survive updates. Run [`values.snapshot`](../../runtime/tests/snapshot.cpp) for storage reuse and copying thresholds. |
