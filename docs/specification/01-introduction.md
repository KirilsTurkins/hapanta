# Scope and notation

Hapanta describes computations over values and over descriptions of values. A single equation can price one item, price a rectangular array of items, and predict the shape of the result for an empty batch. This specification defines the meaning of each use.

## Programs and observations

A program consists of a selected entry, its reachable source modules and a library edition. A host supplies the resources admitted for an execution. A module may contribute declarations, result laws and tests without being the entry. A test run has a different entry from an application run.

The language defines what an observer can distinguish. This includes the following properties.

- A returned value has an element form, an ordered shape and, for named axes, a label at every position. Record fields, tags and sealed identities can matter even when the displayed data look alike.
- A form query describes successful results under the input constraints. The precision of that description matters when another operation needs a known dimension.
- A reached failure can prevent later work. The operation, logical position and ordering of competing faults matter where the rules below specify them.
- Performing requests interacts with the host. The number of performances, their dependencies, replies and visible changes matter. Explicit concurrency can allow several traces.

A conforming implementation can fuse expressions, share storage or run independent cells in parallel within those constraints. A compiler listing, the physical order of arithmetic instructions and a particular memory layout are outside these observations except at a declared [native boundary](28-interoperability.md).

## A calculation at three scales

In this example, the left and right arguments of `Charge` each supply one exact integer per use. The name `item` identifies the axis to collapse. A shared price list has no `order` axis.

```hapanta
q∷ℤ Charge price∷ℤ ← q × price
Total costs∷ℤ[item] ← +/@item costs

"One item, two orders and an empty batch" ⊨
    qty ← [2‿1‿3 ⋄ 1‿0‿4]@[order,item]
    prices ← (120‿75‿35)@[item]
    (2 Charge 120) ≡ 240
    (Total qty Charge prices) ≡ (420‿260)@[order]
    (Total ℤ[order:0,item:3]) ≡ ℤ[order:0]
```

Read the second assertion as `(Total (qty Charge prices)) ≡ (420‿260)@[order]`. For the first row the three products are 240, 75 and 105. For the second they are 120, 0 and 140. The price at each item coordinate is reused across orders. The result has two elements and a surviving axis called `order`.

The final assertion supplies a form directly. No prices or quantities exist in that calculation. The equation consumes `item` and leaves an outer frame of length zero. Compare `Total ℤ[order:2,item:0]`. Two orders now exist, each with a sum over no items. The predicted form is `ℤ[order:2]`, and a successful value calculation on that shape returns two zeros. [Frame agreement](14-cells.md) chooses how often an equation applies. The [fold rule](21-reduction.md) determines the value for each empty sum.

## Terms used throughout

| Term | Meaning in this specification |
| --- | --- |
| Atom | A syntactic unit such as a literal, a selected name or a parenthesized expression. Its value may have any rank. |
| Verb and valence | A callable operation and the number of arguments supplied. A monad takes a right argument. A dyad also takes a left argument. |
| Modifier | Syntax that combines a verb with other operands to produce a verb. A derived verb is the result. |
| Form | A description used to admit values, state constraints or predict a result. A form itself can be passed as an argument. |
| Rank and extent | The number of axes and the length of one axis. A scalar has rank zero. |
| Cell and frame | The part of an argument consumed in one application and the axes left over to enumerate applications. A major cell fixes the first coordinate. |
| Request and reply | A description of an interaction and the result obtained by performing it. |
| Fault | Abrupt termination of an operation. A record representing a failed lookup is an ordinary value. |

The word *cell* also occurs in [versioned cell](25-concurrency.md). That phrase designates shared storage. Array cells are values selected by coordinates.

## Notation and examples

Monospaced text gives source spelling. Symbols such as `x`, `F` and `T` in rule descriptions stand for a value, a verb and a form, respectively. Their use as metavariables creates no predefined names. A half-open interval includes its lower endpoint and excludes its upper endpoint. All element positions and axis ordinals start at zero.

The [grammar](03-grammar.md) defines production notation. The [subject index](31-index.md) links terms such as *frame* and *result law* to their definitions and uses. A quoted test title followed by `⊨` introduces executable assertions. Save a complete example in a UTF-8 file and use `hapanta test file.hap`. Examples are independent unless a file boundary is explicitly named. In a negative listing the first comment quotes a diagnostic fragment of the reference compiler. The required condition is the error described in the text. Implementations may phrase diagnostics differently.

## Authority of the rules

A requirement stated with *must* or as a definition of a result applies to admitted inputs. A permission stated with *may* allows a choice. A precondition names an obligation of the caller. Violating a checked precondition causes rejection or a fault as specified. Where a rule requires a source error, the checker must reject the selected program even when no test reaches the expression. A rule can also leave a check for execution. The [argument checking rules](18-functions.md#when-argument-forms-are-checked) illustrate both outcomes for the same missing axis.

The [execution profile](29-conformance.md) records bounds and unimplemented generalizations. Library examples identify an edition where relevant. Examples, explanatory traces and the [glyph index](30-glyphs.md) illustrate the rules. Where a shorthand would lose a condition, use the detailed rule in the linked chapter. Project conventions, implementation plans and benchmark measurements impose no language requirements.
