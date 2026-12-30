# Terminal application

<img src="resources/app-icon.svg" width="56" height="56" alt="Application icon">

Run the application from this directory. With no arguments in an interactive terminal it opens a searchable command picker.

```sh
hapanta test workspace.hap
hapanta run .
hapanta run . -- --help
hapanta run . -- --version
```

Type `ver` and press Enter to print the version. Use ↑ and ↓ to choose a command, click a result to run it or press Esc to close. The picker restores the shell before printing the result.

## Use in scripts

Arguments go directly to the command parser. With no arguments, redirecting input or output prints plain help. Run `hapanta run . --deny terminal` for the same behavior in an interactive shell. Usage errors go to standard error and return status 2.

## Extend the starter

- [commands/root.hap](commands/root.hap) defines the options and handles requests. Add a flag to `options` and handle it in `Execute`. The picker lists flags that take no value. Use `std.app.cli.Group` to organize subcommands.
- [terminal/picker.hap](terminal/picker.hap) builds a `std.ui.CommandPalette` and its model. [tests.hap](tests.hap) drives it with `std.tui.Start` and `std.tui.Step` without a console.
- [terminal/input.hap](terminal/input.hap) runs the picker with `std.tui.Run`. Cancellation exits quietly, and a missing terminal selects help.
- [main.hap](main.hap) sends the selection through the same command path as an argument. [terminal/output.hap](terminal/output.hap) writes results.

The [development profile](workspace.hap) declares `argv`, `stdout` and `terminal`. The terminal grant supplies the screen size and raw input. The tests need no terminal grant.

[The package](package.hap) embeds [the Hapanta icon](resources/app-icon.svg) as `env.resources.icon`. The picker and command output stay text-only. Replace the project mark with your own SVG before distributing the CLI unless you have separate permission to use it.

## Test commands and preview help

```sh
hapanta build --target test-commands
hapanta build --target preview-help --allow-run
```

`test-commands` runs the [command tests](commands/tests.hap) for flags, help and exit codes. `preview-help` runs those tests first, then launches the CLI with `--help` so you can review the output without opening the picker. Use `--plan` in place of `--allow-run` to inspect the command and its permissions.

Run `hapanta test` to include the picker tests. Use `hapanta build --list` to see the available tasks and profiles.
