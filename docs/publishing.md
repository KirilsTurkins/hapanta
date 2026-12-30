# Publish the language specification

[Documentation](README.md) · [Verification](implementation/testing.md) · [Publisher command](../tools/publisher/README.md)

The [Hapanta publisher](../tools/publisher/main.hap) reads the [chapter index](specification/README.md), resolves [book references](../tools/publisher/book/anchors.hap) and prepares the same [blocks](../tools/publisher/book/blocks.hap) for Markdown and PDF. Both editions contain the same examples, tables, section numbers and licensing text. Guides, implementation notes and library handbooks stay outside the book.

## Generate both files

Run the [publisher command](../tools/publisher/README.md) from the checkout root with `hapanta` on PATH. The application reads `docs/specification` and writes both editions under `build/docs`. The [publisher workspace](../tools/publisher/workspace.hap) supplies the argument list, console output and both grants automatically. The `files` grant covers the checkout and the `system` grant lets [the font reader](library/guides/media/audiovisual.md#find-an-installed-font) look up installed fonts.

The publisher uses the [Markdown tree](library/guides/formats/publishing.md#read-and-edit-markdown) for section positions, links, lists, tables and code fences. It resolves link definitions within each chapter before joining the chapters. The [print styles](../tools/publisher/print/paint.hap) and [page layout](../tools/publisher/print/layout.hap) supply the book's measurements and constraints to [text and page layout](library/guides/formats/publishing.md#lay-out-text-and-pages). The [book adapter](../tools/publisher/print/pdf.hap) passes the measured pages, fonts, destinations and bookmarks to [`std.formats.pdf.Encode`](library/guides/formats/publishing.md#produce-a-printable-document).

| File | Contents |
| --- | --- |
| `build/docs/Hapanta-Specification.md` | Standalone Markdown with a linked contents list, stable numbered anchors and rewritten references |
| `build/docs/Hapanta-Specification.pdf` | A4 pages with selectable text, embedded fonts, page references, clickable contents, cross-references and a bookmark tree |

The [chapter index](specification/README.md) links to [VERSION.txt](../VERSION.txt). The publisher uses that number for the language revision in both editions.

Generated editions stay in the build tree. Edit the chapter files. The publisher stages both results with [`std.io.fs.ReplaceMany`](library/guides/system/operations.md#resolve-references-and-replace-a-group-of-files). If a move fails, the library attempts rollback. Concurrent readers can see a partially updated edition. A crash can interrupt recovery. Close a reader holding an exclusive lock if publication fails. If recovery is needed, the diagnostic identifies the directory containing the previous files.

## Fonts and other options

The PDF writer embeds a subset of each eligible font, includes Unicode mappings for selectable source text and compresses the streams. When a face allows embedding but prohibits subsetting, the writer embeds the full font. The [font reader](../tools/publisher/print/font.hap) checks the font's embedding flags before replacing either output.

Before sharing the PDF, check the license for each chosen face and keep the specification's [credits](specification/README.md). If you also ship the font files, check that the license permits redistribution in that form. See [Microsoft's guidance for Windows fonts](https://learn.microsoft.com/en-us/typography/fonts/font-faq) and the [distribution audit](implementation/license-audit.md#assets-and-generated-material).

The publisher requests Constantia for body text, Segoe UI for headings, Consolas for code and Segoe UI Symbol for missing glyphs. Each face must be installed locally. To pin an edition to specific files, pass one `--resource role=path` per face before `--`. You can omit system access with `--deny system`. A supplied set takes precedence over lookup. Use the same files and compiler to reproduce a layout.

| Resource | Windows | DejaVu |
| --- | --- | --- |
| `serif` | `constan.ttf` | `DejaVuSerif.ttf` |
| `bold` | `constanb.ttf` | `DejaVuSerif-Bold.ttf` |
| `italic` | `constani.ttf` | `DejaVuSerif-Italic.ttf` |
| `heading` | `segoeui.ttf` | `DejaVuSans.ttf` |
| `heavy` | `segoeuib.ttf` | `DejaVuSans-Bold.ttf` |
| `mono` | `consola.ttf` | `DejaVuSansMono.ttf` |
| `symbols` | `seguisym.ttf` | Optional |

The [portable entry point](../tools/publisher/portable/main.hap) accepts the same font resources and leaves out the Windows font lookup. See the [read-only chapter check](../tools/publisher/README.md#quick-start) to validate a book without supplying fonts.

With no arguments the publisher runs `-publish`. Choose another mode after `--`. For output modes, optionally append a checkout-relative output directory such as `out/manual`.

| Mode | Behavior |
| --- | --- |
| `-check` | Check chapter structure, links, fences and tables with read-only access. |
| `-markdown-only` | Write only Markdown. No font resources are needed. An existing PDF stays in place. |
| `-publish` | Write both editions using installed fonts or supplied resources. |
| `-verify` | Exercise [rollback](../tools/publisher/checks/rollback.hap), publish and [verify PDF offsets and destinations](../tools/publisher/checks/verify.hap). Without fonts, only rollback and Markdown run. |

The [Hapanta builder](../tools/builder/plan/edition.hap) uses installed Windows fonts by default. On Linux and macOS it verifies Markdown and rollback without fonts. Set `HAPANTA_DOC_FONTS` before configuring to run the PDF test with a pinned directory on any host. If both families are complete, DejaVu takes precedence.

## Maintain the standard library

Follow the [library contribution workflow](library/maintainers/layout.md#check-a-change) to rebuild the compiler, regenerate the [module directory](library/modules.md), [package directory](library/packages.md), [API reference](library/reference.md) and [contract tables](library/catalog/README.md), then stage and verify the result. The [index command](../tools/publisher/commands/index.hap) compares installed manifests with the checkout. Use `-index` to report drift and `-write` to update the pages as a group. The publisher preserves authored prose and checks for concurrent edits.

For a read-only review, run these commands from the checkout root in PowerShell with the matching compiler on `PATH`.

```powershell
$hap = (Get-Command hapanta).Source
& $hap run tools/publisher --grant files=read:. --grant "spawn=$hap" -- -impact "$PWD" std.formats.xml
& $hap run tools/publisher --grant files=read:. -- -contracts std.http.cookie
& $hap run tools/publisher --grant files=read:. -- -reference "text scalar"
```

`-impact` reports shortest paths to dependencies and dependents. It needs the absolute path of the compiler and the checkout directory. The [source previews](../tools/publisher/commands/preview.hap) need only file access. `-contracts` checks a module or package family and the contracts it uses. `-reference` searches a non-trial call, its direct access role and its source comment for every term.

## Refresh offline data

Supply checkout-relative paths. The generators read only local inputs.

```powershell
hapanta run tools/publisher -- -mediatypes media-types.xml library/packages/messaging/mail/mime/registry.hap
hapanta run tools/publisher -- -idna IdnaMappingTable.txt DerivedJoiningType.txt Scripts.txt
hapanta run tools/publisher -- -texttables indexes.json DerivedBidiClass.txt BidiMirroring.txt BidiBrackets.txt
hapanta run tools/publisher -- -zones zoneinfo
```

The [media generator](../tools/publisher/data/mediatypes.hap) reads the [IANA export](https://www.iana.org/assignments/media-types/media-types.xml) and updates the [MIME registry](../library/packages/messaging/mail/mime/registry.hap). Review the date and counts, then run the messaging tests.

The [IDNA generator](../tools/publisher/data/idna.hap) pins the Unicode 18.0.0 [lookup table](https://www.unicode.org/Public/18.0.0/idna/IdnaMappingTable.txt), [joining types](https://www.unicode.org/Public/18.0.0/ucd/extracted/DerivedJoiningType.txt) and [scripts](https://www.unicode.org/Public/18.0.0/ucd/Scripts.txt). Run it with the original input bytes to update the [compressed ranges](../library/packages/text/unicode/idnaprops.hap) used by host names.

The [text generator](../tools/publisher/data/texttables.hap) checks the original bytes of the [WHATWG indexes](https://encoding.spec.whatwg.org/indexes.json), [Unicode 18 bidirectional classes](https://www.unicode.org/Public/18.0.0/ucd/extracted/DerivedBidiClass.txt), [mirroring table](https://www.unicode.org/Public/18.0.0/ucd/BidiMirroring.txt) and [bracket pairs](https://www.unicode.org/Public/18.0.0/ucd/BidiBrackets.txt). Review digest changes together with the text fixtures.

The [zone generator](../tools/publisher/data/zones.hap) reads a reviewed tree of ordinary [TZif files](https://www.rfc-editor.org/rfc/rfc9636.html) without leap corrections. In the tree root, supply `names.txt` with the [IANA release](https://www.iana.org/time-zones) on the first line and a relative zone name or alias on each subsequent line. For example, include `Europe/Berlin` and `Etc/UTC`. Each name must resolve to a file in the tree. Check coverage of aliases and review any discontinued names before publishing the replacement.

The generator uses `std.time.tzif` to expand supported future rules through 2500. Supply complete transition data when the file has no footer. Unspecified designations, unsupported footers and offsets outside the signed 17-bit field stop the update. The index shares identical sequences across names. Keep the four-day overlap around the start and end of the Gregorian cycle. Run the calendar cases and `standard.time.named` in both modes and compare historical transitions with the source data.

## Check changes across the documentation

Run the [documentation audit](../tools/publisher/checks/audit.hap) and [glyph check](../tools/publisher/checks/glyphs.hap) from the checkout root after moving or renaming a page. The last command checks just the book.

```powershell
hapanta run tools/publisher/checks/audit.hap --grant files=read:. --grant stdout
hapanta run tools/publisher/checks/glyphs.hap --grant files=read:.
hapanta run tools/publisher --grant files=read:. --deny system -- -check
```

The [link checks](../tools/publisher/book/links.hap) follow local paths and fragments, including references into the source tree. Give each page a distinct title and nest headings one level at a time. Use the `hapanta` fence for Hapanta listings.

The audit checks the entire documentation tree with the same parser that lays out book tables. Give every table a header, an alignment row and at least one data row. Keep the column count consistent and escape a literal pipe as `\|` inside a cell.

The [site audit](../tools/publisher/checks/site.hap) starts with the repository README and follows the documentation home to pages in `docs/`, `tools/`, `library/tests/` and `runtime/`. The [checkout scan](../tools/publisher/shared/checkout.hap) excludes dependencies installed under `tools/textmate/node_modules/`. Links from the [TextMate guide](../tools/textmate/README.md) still have to resolve.

Follow the [library Markdown layout](library/maintainers/layout.md#library-markdown-layout) for package folders, navigation, examples and checkout-only links. The [staging script](../cmake/StageGuides.cmake) preserves the guide directories and adjusts links to installed sources. For generated tables and executable library examples, follow the [library checks](library/maintainers/checks.md).

## Add or revise a chapter

1. Give each chapter a two-digit prefix in `specification/`. Use one level-one title and level-two section headings. Use unique, plain-text headings within a chapter. The book supplies the numbers.
2. In [the index](specification/README.md) put one numbered link under a part heading. For example, the seventh entry links to `07-type-system.md` with the exact source title “Values and forms”. The top-level title, bold language edition and copyright line supply the front matter.
3. Link a rule to the chapter filename and optional Markdown heading fragment. A fragment alone refers to the current chapter. In the combined file a chapter link to `04-names.md` becomes a link to `#s-4`. The PDF also prints the section number. Keep local book references within the selected chapters.
4. Use paragraphs, single-level lists, pipe tables and fenced code. Put a blank line around each block. Prefer short table headings. Break code at valid source boundaries so it remains legible in print. The renderer reports an overlong listing instead of truncating it.
5. For a new numbered chapter with programs, include its number in the appropriate [application test group](../compiler/tests/app.cmake). Update the [glyph index](specification/30-glyphs.md) for new symbols. Link every new rule section from at least one entry in the [subject index](specification/31-index.md), keeping subjects in alphabetical order.

Use single backticks for source spelling, asterisks for emphasis and inline Markdown links for cross-references. Links in source listings and inline code remain literal. Start and end a table row with a pipe. Escape a pipe within a cell as `\|`, including inside inline code. Use `---:` in the separator row for a right-aligned numeric column.

The build checks the front matter and chapter list against the source tree. An empty or repeated part, an unlisted chapter, a mismatched title, an out-of-order number, a duplicate heading, an unfinished fence or an unresolved book reference stops publication. The Hapanta tests also check navigation from the [documentation home](README.md) and render the book when the required fonts are available. An explicit but invalid `HAPANTA_DOC_FONTS` fails that test.

## Test examples

The [specification driver](../compiler/tests/app/specification_test.go) reads the fence information and runs examples with normal compilation and with `--no-opt`. Each example is its own file except for grouped workspace listings.

| Fence information | Expected result |
| --- | --- |
| `hapanta` | A standalone program containing at least one passing named test. |
| `hapanta run` | Successful execution. The first `⍝ ` comment gives the expected stdout after trimming the outer whitespace. |
| `hapanta check` | Successful analysis of a declaration or file. |
| `hapanta kernels` | Successful native kernel object generation. |
| `hapanta reject` | Analysis fails. The first comment contains the expected diagnostic fragment. |
| `hapanta fault` | Analysis succeeds. Running the file fails with the diagnostic fragment in the first comment. |
| `hapanta test-fault` | Analysis succeeds. The test runner reports the stated failure. |
| `hapanta file relative/path.hap` | A complete file in a temporary workspace shared within the chapter. Each `tests.hap` runs as a suite. |
| `hapanta reject relative/path.hap` | A root in the same workspace. Checking the file must fail for the reason in the first comment. |
| `hapanta fault relative/path.hap` | A root in the same workspace. Checking must succeed and execution must fault for the stated reason. |

Give each workspace file a distinct local path. Include at least one suite or named failure. All files are written before any root is checked so listing order cannot change import resolution.

Use `ebnf`, `text`, `cpp` or `powershell` for grammar, notation, native excerpts and commands. The [guide tests](../compiler/tests/app/guides_test.go) separately check the tutorial, the [diagnostic exercises](guides/debugging.md), calculations, package files and programs that need launch grants.

## Check the release documentation

Use a [test-enabled build](implementation/testing.md#run-the-tests) of the candidate revision. Run these checks from the checkout root. The [toolchain release tests](implementation/testing.md#verify-a-compiler-release) cover the compiler and its companions separately.

```powershell
ctest --preset verify --no-tests=error -R '^(documentation([.].*)?|glyphs|specification[.].*)$'
ctest --preset verify --no-tests=error -R '^standard[.](index|catalog([.].*)?|examples|unicode[.]examples|guides([.].*)?|(ml|network)[.]guides|ui[.]guide|staging)$'
```

| Check | What to verify |
| --- | --- |
| Source and installation | Resolve local links and run the listings. Open the installed `standard/README.md`, follow a guide to its source, and check that removing checkout-only notes leaves useful instructions. Fix [generated index drift](#maintain-the-standard-library) at the source. |
| Editions | `documentation.publish` works from a copy of the chapters and [VERSION.txt](../VERSION.txt) under `Testing/publisher/` in the build tree. Look in `output/` for both editions. If the test produced only Markdown, [supply the fonts](#fonts-and-other-options) and [generate both files](#generate-both-files) before reviewing them. |
| Navigation and layout | Match the revision, title and credits in both editions to the [chapter index](specification/README.md). Follow a cross-reference in Markdown and the corresponding PDF bookmark. Inspect a wide table, a multiline example and the last page of the subject index. |
| Release assets | Review the [license inventory](implementation/license-audit.md#repeat-the-audit) and check that any performance claims identify the [measured compiler](../tools/benchmarker/README.md). Compare the [download instructions](../tools/installer/README.md#choose-a-download) with the [release contents](../tools/releaser/README.md#release-contents). |

Keep preview files in the build tree. For the [initial release](../tools/releaser/README.md#publish-the-initial-commit), upload the verified editions built with the measured compiler. For subsequent releases the [releaser](../tools/releaser/README.md#promote) generates the two upload files again and records their digests under `build/releaser/<promotion commit>/`.
