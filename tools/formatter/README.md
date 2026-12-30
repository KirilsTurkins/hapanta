# Hapanta formatter

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Use `hapanta fmt` to normalize blank lines in Hapanta source files. Check mode lists the paths that would change.

## Quick start

From your project directory, review the list before applying the changes.

```sh
hapanta fmt .
hapanta fmt -w .
```

Check mode leaves files untouched. A clean check prints nothing.

## Usage

### Choose files

With no paths the formatter visits `library` and `tools` under the current directory. Name files or directories to narrow the selection. Use `--` before a path starting with a hyphen.

```sh
hapanta fmt --version
hapanta fmt -w src "shared code/math.hap"
hapanta fmt -- -example.hap
```

The formatter prints paths discovered during a directory walk with `/` separators on all hosts. It preserves the spelling of an explicitly named file. It visits directories in sorted order, skipping links, directories named `tests`, `build` or `.hapanta`, and files named `ucd.hap`. Only regular files ending in lowercase `.hap` qualify. You can explicitly name a file inside a skipped directory.

### Formatting rules

The [spacing pass](layout/spacing.hap) keeps every nonempty line byte for byte, including indentation, spaces inside strings, trailing spaces and comments. It collapses consecutive empty lines, keeps at most one leading empty line and ends the file with exactly one LF. An empty file becomes one LF.

For example, consider two adjacent equations.

```hapanta
Double x ←
    x + x
Twice x ⇐
    Double x
```

The formatter inserts a blank line before the second header.

```hapanta
Double x ←
    x + x

Twice x ⇐
    Double x
```

This rule applies when an unindented line ends in a space followed by `←` or `⇐` and the previous line starts with four spaces. Neither line may be a comment. A line containing only spaces counts as nonempty.

### Exit status

| Code | Meaning |
| --- | --- |
| 0 | All selected files were clean or the requested changes were written. |
| 1 | Check mode found changes. Files are untouched. |
| 2 | Invalid option, inaccessible path, I/O failure or invalid input. |

Each changed path goes to standard output. Errors go to standard error. Input must be UTF-8 without carriage returns. In write mode each replacement is staged separately. An error stops the walk and leaves earlier successful writes in place.

## Build and test

The [entry point](main.hap) parses [options](command.hap). The [spacing rules](layout/spacing.hap) transform text without file grants. The [file adapter](source/files.hap) uses `std.dev.sources` for traversal and `std.io.fs` for replacement.

Use `check-layout` to check the spacing rules independently. The [workspace](workspace.hap) also offers `--target check-formatting --allow-run` to preview changes to the formatter’s own sources.

```sh
hapanta check tools/formatter/workspace.hap
hapanta build tools/formatter/workspace.hap --target check-layout
hapanta test tools/formatter/workspace.hap
```

Use [the tool builder](../builder/README.md#quick-start) with `build formatter` and `cli formatter` to rebuild the installed companion and run its [command tests](tests/cli.hap) in a private directory. The suite uses `std.dev.test.Cli` to exercise the real command and check the exit status and output.

Use `hapanta fmt` for absolute paths and paths containing `..`. The launcher starts the formatter in the requested path's parent so its file grant stays local. To run the source directly on a relative path, supply the grants explicitly.

```sh
hapanta run tools/formatter/main.hap --grant argv --grant stdout --grant sink=stderr --grant files=rw:. -- tools/formatter
```
