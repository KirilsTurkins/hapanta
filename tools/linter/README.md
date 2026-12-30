# Hapanta linter

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Run `hapanta lint` in a Hapanta project to check the current directory. The linter reads source files, requests compiler analysis and reports findings without executing your program or editing files. You can also name individual files and directories.

## Quick start

Run these commands in a project directory to check the source and see the available rules.

```sh
hapanta lint
hapanta lint --list-rules
```

A clean check produces no output. To check a compiler checkout, select a project such as `hapanta lint tools/formatter` to avoid intentionally invalid test fixtures.

## Usage

### Choose files and warnings

```sh
hapanta lint --version
hapanta lint src tests
hapanta lint --compact "shared code/prices.hap"
hapanta lint --only=H101,H102 src
hapanta lint --disable=H104 --allow-warnings .
hapanta lint --jsonl src
```

### Read a finding

Suppose `prices.hap` contains a calculation that still uses a test value.

```hapanta
⍝ Double an amount in cents.
Double cents ⇐ 2 × 100
```

Running `hapanta lint prices.hap` identifies the ignored argument.

```text
prices.hap:2:8: warning [H101] Unused 'cents'. Remove the binding or use _ for an ignored parameter.
    | Double cents ⇐ 2 × 100
    |        ^^^^^
```

Here the calculation should use the amount passed by the caller. A test with a different value prevents the same mistake.

```hapanta
⍝ Double an amount in cents.
Double cents ⇐ 2 × cents

"Double uses the supplied amount" ⊨ 14 = Double 7
```

Both line and column start at one. A column counts Unicode scalar values, so a four-byte character occupies one position. The width counts scalars too. The terminal view replaces control characters with visible markers and shortens long excerpts. Use the numeric location when a font renders a glyph across multiple cells.

### Rules

Errors stay enabled for every invocation. Fix encoding errors first. The linter avoids binding warnings on a partially parsed file and reports compiler failures in dependencies at their original locations.

| Error | Meaning and action |
| --- | --- |
| H001 | The compiler reported a problem. Check the name, syntax, form or project dependency at the reported location. |
| H002 | A byte sequence is invalid UTF-8. Reopen using the original encoding and save as UTF-8. |
| H003 | A carriage return occurs in the source. Save using LF line endings. |
| H004 | A suppression is missing a warning code, names an unknown code or attempts to silence an error. |

Warnings follow the [project conventions](../../docs/conventions.md).

| Warning | Meaning and action |
| --- | --- |
| H101 | A local name or parameter has no visible use. Check for an unintended constant. Use `_` for an ignored argument or `_ ← expression` to [evaluate a check and discard its value](../../docs/specification/05-evaluation-order.md). |
| H102 | A private top-level declaration has no references in its scope. Check callers before removing the declaration. |
| H103 | A binding hides a visible outer name. The message includes the original line. Rename the inner binding if the two names mean different things. |
| H104 | A public name other than `Main` has no documentation. Put a `⍝` comment directly above one of its declarations. |
| H105 | A test repeats a title in the same source file. Describe the case that distinguishes it from the first test. |
| H106 | A test title is empty or contains only whitespace. Name the expected behavior. |
| H201 | A line ends in spaces or tabs. Remove the trailing whitespace. |
| H202 | A tab appears in indentation. Indent with spaces. |
| H203 | The file has no final LF. |
| H204 | An extra blank line appears between definitions or at the end of the file. |
| H205 | A Unicode direction override or isolate can change the displayed order of source. Review the character even in comments or literals. |

Use [`hapanta fmt`](../formatter/README.md) to review repairs for H203 and H204. The formatter preserves all nonempty lines, including trailing spaces.

### Select warnings

Options precede paths. Use `--` before a filename beginning with a hyphen. `--only=H101,H102` selects a new set of warnings and `--disable=H104,H105` removes codes from the current set. The linter applies these options from left to right. Use `--list-rules` to see the installed codes.

To keep an exception local, end the affected line with `⍝ lint:ignore`, a space and a comma-separated list of warning codes. A reason can follow the list. Only a comment on that line applies. Text inside a string cannot suppress a diagnostic.

```hapanta
⍝ Return a fixed amount for every customer.
Fixed customer ⇐ 100 ⍝ lint:ignore H101 keep the callback signature
```

### Use in a build

| Exit | Meaning |
| --- | --- |
| 0 | No enabled findings, or warnings only with `--allow-warnings`. |
| 1 | At least one error or a warning that counts toward failure. |
| 2 | Invalid option, inaccessible file, failed inspection or output failure. |

Findings go to standard output. Operational failures go to standard error. Use `--compact` for one line per finding or `--jsonl` for one JSON object per finding. The earlier example produces this object.

```json
{"code":"H101","column":8,"file":"prices.hap","line":2,"message":"Unused 'cents'. Remove the binding or use _ for an ignored parameter.","severity":"warning","width":5}
```

In PowerShell, capture the status before starting another native command.

```powershell
$findings = hapanta lint --jsonl src
$status = $LASTEXITCODE
$findings | ForEach-Object { $_ | ConvertFrom-Json } | Group-Object code
exit $status
```

### Scope and implementation

The [standard file walker](../../library/packages/development/protocols/devsources.hap) visits directory entries in sorted order. It includes tests, skips links and directories named `build`, `.hapanta`, `.git`, `.idea` or `.vs`, and selects regular lowercase `.hap` files except `ucd.hap`. In a compiler checkout, target the projects you want to check. A whole-checkout scan includes intentionally invalid regression fixtures and library modules that require internal compiler bindings.

The [entry point](main.hap) uses the `analysis` grant to pass the validated source to the sibling compiler. The inspector accepts up to 8 MiB per document. [Binding checks](rules/analysis.hap) use the compiler's resolved references and declaration scopes. A field label, a comment or a string containing a parameter's name does not count as a use. Direct request bindings can intentionally discard replies. A recursive reference counts as a use even when nothing else calls that verb. H102 cannot establish whole-program reachability.

The [layout rules](rules/layout.hap) operate on physical lines. The [reporter](output/report.hap) orders findings by position within each file.

## Build and test

The [rules package](rules/package.hap) keeps binding analysis, layout and suppression directives separate. The [output package](output/package.hap) renders one ordered set of findings for all output formats.

Use `check-rules` to check diagnostics without the report renderer. To print the available codes from this checkout, use `--target list-rules --allow-run`.

```sh
hapanta check tools/linter/workspace.hap
hapanta build tools/linter/workspace.hap --target check-rules
hapanta test tools/linter/workspace.hap
```

Use [the tool builder](../builder/README.md#quick-start) with `build linter` and `cli linter` to rebuild the installed companion and run its [command tests](tests/cli.hap) in a private directory. The suite uses `std.dev.test.Cli` to exercise the real command and check the exit status and output.
