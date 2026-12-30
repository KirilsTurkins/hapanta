# Guides

[Documentation](../README.md) · [Library](../library/README.md)

Start with [Hapanta on your PATH](../../tools/installer/README.md#choose-a-download). Keep each exercise in a fresh directory so package discovery and saved state stay predictable. Examples that use the repository’s `tools/` or `library/tests/` directories need a source checkout.

## Learn the language

1. [Your first program](tour.md) starts with data, defines a verb and checks its result with a test.
2. [Worked examples](examples.md) turn everyday calculations into small programs. Follow the invoice and file examples for failure handling.
3. [Diagnose a program](debugging.md) by working through an axis mismatch, arithmetic overflow and a failing assertion.
4. [Build and consume a package](packages.md) separates a calculation from its caller and shows how to publish and fetch an exact release. Use [project conventions](../conventions.md) to choose names and interfaces as a project grows.
5. [Write a test suite](../library/guides/development/testing.md) introduces table-driven checks, scoped fixtures, child programs and CI reports.

## Build an application

| Goal | Exercise | What to check |
| --- | --- | --- |
| Choose a project | [Starter comparison](starters/README.md) | Entry modules, manifests and launch grants |
| Build and verify a workspace | [Build tasks and profiles](builds.md) | Package selection, repeat builds and local release files |
| Build a terminal interface | [Interactive counter](../library/guides/ui/terminal.md#run-a-small-app) | Keyboard focus and a [headless interaction test](../library/guides/ui/terminal.md#test-one-interaction) |
| Make a desktop app | [Small window](../library/guides/ui/interfaces.md#make-a-small-window) | State changes and redraws with `std.ui` |
| Join request fields to a JSON feed | [Team report](reports.md) | Repeated parameters and teams with zero matches |
| Browse grouped CSV data | [Desktop stock totals](dashboard.md) | Search and rendering without opening a window |
| Process a large file | [Batched CSV import](imports.md) | Quoted newlines and a bad final row |
| Validate a supplier document | [XML delivery](xml.md) | Namespace, identifier and receipt |
| Traverse an API | [Paginated totals](pages.md) | Cursor handling and retry budgets |
| Trace a multi-package application | [Backend starter](starters/README.md#follow-an-update) and [Giga support desk](../../tools/benchmarker/suites/giga/README.md) | Permissions, concurrent edits and persistence |
| Switch implementations | [Provider interfaces](providers.md) | The contract observed by both callers |
| Integrate a native caller | [C++ embedding](embedding.md) | Object symbols and argument layout |

For larger workloads, run the [macro examples](../../tools/benchmarker/suites/macro/README.md). The [event gateway](../../tools/benchmarker/suites/macro/serialization/README.md) traces a message from ingestion to publication. The [marketplace](../../tools/benchmarker/suites/macro/marketplace/README.md) follows settlement, refunds and invoice generation.

## When a command fails

Use the [troubleshooting table](debugging.md#when-the-problem-is-elsewhere) to narrow down the cause. Check `hapanta --help` for command arguments, then verify the [launch grants](../library/guides/application/host.md) and [input forms](../specification/07-type-system.md). Look up unfamiliar symbols in the [glyph index](../specification/30-glyphs.md) and library calls by [module](../library/modules.md).
