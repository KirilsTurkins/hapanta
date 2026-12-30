# Conventions for Hapanta projects

[Documentation](README.md) · [Package walkthrough](guides/packages.md)

Use these defaults when starting an application, a reusable package or a single-file calculation. They give a reader a way to find the public equations, see the units and shape of an answer and identify which operations can touch the outside world. The [language specification](specification/README.md) defines the compulsory rules. Layout, vocabulary and project boundaries below are recommendations unless the language or launcher requires them.

Run [`hapanta lint .`](../tools/linter/README.md) to check a project for unused names, shadowing, missing public documentation and layout problems. Review blank-line changes with [`hapanta fmt .`](../tools/formatter/README.md) before applying them with `hapanta fmt -w .`.

## Choose a project boundary

Keep a small calculation in one `.hap` file with a few named tests. For example, [the event gateway](../tools/benchmarker/suites/macro/serialization/serialization.hap) keeps its parser, message filter, JSON writer, test and `Main` together. You can run that file directly without a manifest.

Split a module when it has a useful interface of its own. Sibling modules in the same directory can share verbs through `here`. Add a package when another project needs that interface under a separate name. Version a library when publishing it for other workspaces.

For an application with a reusable billing rule, a typical local workspace looks like this.

```text
orchard/
    workspace.hap
    prices/
        package.hap
        invoice.hap
        tests.hap
    shop/
        package.hap
        main.hap
        receipt.hap
        tests.hap
        README.md
```

- Group related packages under directories such as `domain/tickets/` and `domain/watches/` when each has its own public interface. List each package path in the workspace. Name dependencies after the concepts callers use, for example `tickets.command.Valid`. Moving a package then requires only a workspace path change.
- Give each package one directory. Keep sibling modules beside `package.hap`. In this example `invoice.hap` belongs to `prices` and `receipt.hap` belongs to `shop`.
- In a project with a `src/` tree, put files that ship with the program in a sibling `resources/` directory. [Bundle](guides/packages.md#bundle-a-file-with-an-application) public defaults at build time, validate them at startup and pass the values to the services that use them. Keep user-editable settings and secrets outside the executable.
- Choose a stable owner and purpose for the package identity, such as `"orchard/prices"`. Let the caller choose a short dependency alias, such as `cost`. Avoid aliases that also name common local records.
- Prefer `main.hap` for the application entry and `tests.hap` for tests. The manifest selects `entry: "main.Main"`. Another filename works equally well when the entry matches, for example `entry: "report.Main"` for `report.hap`. Libraries can omit `entry`. Put reusable calculations in modules that can be imported without starting the application.
- Keep generated output, credentials and machine-specific state outside the source modules. In the project README, give the supported compiler and edition, how to test and run, what access is needed and what files a run may change.

The [package walkthrough](guides/packages.md) builds this two-package workspace and shows how to check its visibility rules and publish an exact release. For a larger example, [follow a support desk request across packages](guides/packages.md#follow-a-request-across-packages). Its [application manifest](../tools/benchmarker/suites/giga/hapanta/src/desk/app/package.hap) selects `main.Main`.

## Names that read as equations

| Name | Convention | Examples |
| --- | --- | --- |
| Verb or verb parameter | Initial capital, describe the operation | `Subtotal`, `ReadHeader`, `Combine` |
| Value or form | Lowercase initial, describe the thing or its representation | `lines`, `unitCents`, `line` |
| Record label | Stable domain noun, including units where ambiguity is likely | `distanceMetres`, `dueAt`, `quantity` |
| Module or dependency alias | Short lowercase domain name | `invoice`, `cost` |
| Axis | Singular name for the entity being indexed | `item`, `day`, `station` |
| Extent | Distinguish the length from the axis | `[day:n]`, `[item:count]` |

Case affects [grammatical role](specification/02-lexical-structure.md#identifiers-and-roles). A change from `total` to `Total` changes how a phrase is read. Reserve `i`, `n`, `x` and `y` for small scopes with an obvious meaning. Prefer `here.invoice.Subtotal` over a locally renamed verb when the owner clarifies the calculation. Bind a short verb locally when it occurs throughout a single equation.

Use the same axis label when two inputs index the same domain in the same order. Equal lengths alone do not establish that relationship. Align records by key first when different producers may use different orders. Call out the order, duplicate policy and empty case at the point where a collection enters the interface.

## Documentation comments

Begin a module with a short block of `⍝` comments about the domain and shared assumptions. Leave a blank line after the introduction. Put a member's comment on the lines immediately before its declaration. The [language server](../tools/lsp/README.md) can surface these comments when hovering a module or member.

```hapanta
⍝ Invoice amounts use integer cents.
⍝ A negative quantity represents a return.

quantity∷ℤ Priced unitCents∷ℤ ← ⟨quantity: quantity, unitCents: unitCents⟩
line ← ℤ Priced ℤ

Charge x∷line ← x.quantity × x.unitCents

⍝ Sum a vector of line items in cents before tax.
⍝ An empty invoice costs zero.
Subtotal lines∷line[item] ⇐ +/@item Charge lines

"Returns reduce the subtotal" ⊨
    lines ← [(3 Priced 50) ⋄ (¯1 Priced 50)]@[item]
    (Subtotal lines) ≡ 100
    (Subtotal 0 ↑ lines) ≡ 0
```

The comment tells a caller what is counted. The equation tells a reader how to count it. Document any rounding, normalization, missing values and lifetime restrictions that the heading does not express. A useful request comment also says whether an error can follow a partial write and how a caller can tell.

## Source layout

Use UTF-8, LF line endings and a final newline. Indent a block with four spaces. Keep related cases together in their intended order, with one blank line between independent definitions. Use one statement per line in a multi-step body. Reserve `⋄` for short, related phrases such as the two records in the example.

| Write | Why |
| --- | --- |
| `price ← 12`, `Twice x ⇐ 2 × x` | Spaces separate a binding and the two arguments of a dyadic verb. |
| `amount∷ℤ`, `sales.cents`, `+/@item` | A constraint, field selection or axis qualifier stays attached. |
| `⟨code: "A", quantity: 3⟩` | A space after a field label and comma makes record boundaries visible. |
| `(Subtotal lines) ≡ 100` | Parentheses delimit a subexpression whose position matters to the reader. |
| `⟨found: row⟩ ↞ result` | Keep the alternative and extracted binding on the same line. |

If a line becomes hard to scan, introduce a name for a meaningful intermediate result or use a multiline block where the [grammar](specification/03-grammar.md) permits one. Preserve the grouping of a right-to-left phrase. Keep quoted text, numeric strands, glyphs and axis lists intact. A replacement that looks similar in another font can have a different code point.

## Public contracts

Keep helpers local with `←`. Use `⇐` for declarations that another module needs. List only the intended external modules in `exposes`. A shared equation can use private helpers, as `Subtotal` uses `Charge` above. A module that needs a common representation can expose a constructor and observations while keeping its representation key local.

Specify a cell when it is essential to the operation. An invoice needs a vector of items. A single charge only needs one line and can apply across a frame. Prefer a named form for a repeated record contract. Add a [result law](specification/19-laws.md) when a caller must predict a result that a value-dependent implementation cannot establish on forms. Test that promise against concrete results, including an empty frame.

Treat field labels, alternatives, axis order, accepted forms, units and required access as part of the interface. An unchanged verb name can still hide an incompatible change. Publish changed libraries under a new immutable release and update the exact links in consuming workspaces. Record migrations with a before-and-after call and the changed result.

## Requests and failures

Keep parsing, decisions and formatting in ordinary equations. Give the entry point responsibility for obtaining capabilities and passing each worker just the handles it uses. Keep `⎕` visible at the place where a request is performed. A test can then supply a scripted source or sink without opening the real resource.

Use distinct tags for outcomes a caller can handle, such as a missing item and a malformed input. Use `↞` where an unmatched reply should propagate to the caller. Handle it locally when this layer can add context or recover. Preserve the identity of a failed item, the original error and any confirmed progress. For a borrowed view, return a durable summary or an owned copy before the scope ends.

For a real boundary, see the [file total](guides/examples.md#files). Its pure step identifies the bad line, the reader owns the stream and the entry point chooses an exit status.

## Tests that explain the contract

Give a test a sentence that names the observable behavior. Keep the fixture small enough to compute its answer by hand. Test a representative success, the smallest valid input, a boundary or disagreement and each recoverable failure. Check both the value and the shape when axis labels or order are public. For requests, check the trace or the committed result as well as the reply.

A library's public examples should also work from a consumer package. Run its tests after changing visibility or a locked release. For an application, test the pure decisions first and then one complete invocation with its declared grants. See [testing and failures](specification/26-error-handling.md) for what an assertion checks.
