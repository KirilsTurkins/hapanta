# Hapanta specification publisher

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Build standalone Markdown and PDF editions of the [language specification](../../docs/specification/README.md) from the same chapters.

## Quick start

From the checkout root, check the chapters on any platform.

```sh
hapanta run tools/publisher/portable/main.hap --grant argv --grant stdout --grant files=read:. -- -check
```

On Windows run `hapanta run tools/publisher` to publish with installed fonts. On other platforms use [the portable entry point](portable/main.hap) with [explicit font resources](../../docs/publishing.md#fonts-and-other-options). Open `build/docs/Hapanta-Specification.md` or `build/docs/Hapanta-Specification.pdf`. Edit the source chapters and regenerate the editions to make changes.

## Usage

### Choose an edition

Pass a mode after `--`. Output modes accept an optional checkout-relative destination, for example `hapanta run tools/publisher -- -markdown-only out/manual`.

| Mode | Result |
| --- | --- |
| `--version` | Print the Hapanta release and exit. |
| `-check` | Validate the chapters without writing files. |
| `-publish` (default) | Produce Markdown and PDF using the [publication fonts](../../docs/publishing.md#fonts-and-other-options). |
| `-markdown-only` | Write Markdown without loading fonts or replacing the PDF. |
| `-verify` | Exercise rollback and check the published editions, including PDF offsets and destinations when fonts are available. |

The [workspace](workspace.hap) supplies the checkout and font access for publication. The [command dispatcher](commands/dispatch.hap) also supports [library indexes and reference previews](../../docs/publishing.md#maintain-the-standard-library) and [offline data updates](../../docs/publishing.md#refresh-offline-data).

## Build and test

The [chapter index](book/index.hap) determines reading order. [Chapter parsing](book/chapter.hap) collects sections, [anchors](book/anchors.hap) resolve references and [book assembly](book/book.hap) renders Markdown. For print, [measurement](print/measure.hap) and [pagination](print/layout.hap) share the standard graphics library. The [PDF adapter](print/pdf.hap) prepares the pages, fonts, links and bookmarks for `std.formats.pdf.Encode`.

```sh
hapanta check tools/publisher/workspace.hap
hapanta build tools/publisher/workspace.hap --target portable --jobs 2
```

The `portable` target checks the workspace, runs the workspace tests and builds the [portable command](portable/main.hap) with its dependencies. Use this target on Linux and macOS. On Windows, `hapanta verify tools/publisher/workspace.hap` also builds the [entry for installed fonts](main.hap).

Use `--target test-book` or `--target test-catalog` to focus on one test package. Workspace tests cover [command options](tests.hap), the [book and its layout](tests/specification.hap) and [catalog and data generation](tests/library/catalog.hap). Run `cli publisher` with the [tool builder](../builder/README.md#quick-start) to check [diagnostics for malformed inputs](tests/rejections.hap). Each case runs in a separate process because a source fault stops the computation. Run the [documentation checks](../../docs/publishing.md#check-changes-across-the-documentation) after changing a page or link. The [publication test](../../cmake/Publisher.cmake) uses a private copy of the chapters and delegates font selection to the [Hapanta builder](../builder/plan/edition.hap).
