# Hapanta library

[Documentation](../README.md) · [Application guides](../guides/README.md) <!-- checkout -->

[Module index](modules.md) · [API reference](reference.md) · [Guides by task](guides/README.md) · [Package index](packages.md) · [Installed sources](sources.md)

Start with the **module index** if you know a name. In the editor, type `std.` and complete one level at a time. A family can offer general operations such as `std.http.Method` and specialized ones such as `std.http.cookie.Parse`.

For examples, choose a task in [values and data](guides/README.md#values-and-data), [applications and storage](guides/README.md#applications-and-storage) or [communication and identity](guides/README.md#communication-and-identity).

Use the [API reference](reference.md) to check which argument goes on each side of a name, whether a call performs a request, and which access role it uses. Search for an ordinary word such as `cursor` or `deadline` to find related operations across modules.

The installed toolchain supplies one standard library to standalone files and every package in the workspace. A trailing `+` in the index marks an experimental contract. Omit the mark in source.

For a change to the library, use the [contract catalog](catalog/README.md) to trace dependencies and access by operation. Check the [edition rules](../specification/27-editions.md) and [maintenance guide](maintainers/README.md) before changing an interface. <!-- checkout -->

## Find the operation behind a call

Suppose a program reads the clock and then parses a saved timestamp. Start at the module.

```powershell
hapanta standard --modules std.time
hapanta standard std.time
hapanta source std.time.ParseInstant --path
hapanta standard --bindings std.time.Now
hapanta check std.time
```

Browse the time family, then check the spelling, valence and request marker for each operation. Open the path returned by `source`. The parser shares [calendar arithmetic](../../library/packages/time/civil/gregorian.hap) through its `dates` dependency. Parsing text needs no clock. The binding report shows how `std.time.Now` gets the current time through a native operation. The [clock example](guides/application/host.md) supplies that capability. The last command checks the installed module.

For a program, use `hapanta standard --used main.hap`. The listing follows selected source declarations, including helpers. It describes possible calls before code elimination. An executed request trace and the imports of a linked executable answer different questions.

## Start with an application

Use `hapanta new --list` for starting points. Try `hapanta new cli first`, then `hapanta test first` and `hapanta run first`.

- Start with a [command-line tool](../../tools/starters/templates/cli/README.md), [terminal interface](guides/ui/terminal.md), [native desktop UI](../../tools/starters/templates/desktop/README.md) or [backend service](../../tools/starters/templates/backend/README.md).
- In the checkout, compare the [micro kernels](../../tools/benchmarker/suites/micro), run a [macro example](../../tools/benchmarker/suites/macro/README.md) or inspect the [Giga support desk](../../tools/benchmarker/suites/giga/README.md). <!-- checkout -->

For guided examples, see the [application walkthroughs](../guides/README.md#build-an-application) and [starter comparison](../guides/starters/README.md). <!-- checkout -->
