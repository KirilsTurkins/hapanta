# Publish documents and read structured content

[Library](../../README.md) · [Guides](../README.md) · [std.formats](../../modules.md#formats) · [Formats packages](../../packages.md#formats)

These operations take values in memory. They need no file or network grants. The [archive owner](../../packages.md#data) uses checked ZIP member names, an extraction budget and namespace-aware XML. A successful read extracts text. Layout, styling, macros, digital signatures and embedded objects do not round-trip.

## Exchange text and slides

```hapanta
"Keep text literal in a Word document" ⊨
    lines ← "A & B"‿"Price < 30"
    ⟨bytes: data⟩ ↞ std.formats.docx.Encode lines
    (65536 std.formats.docx.DecodeWithin data).paragraphs ≡ lines
    (1 std.formats.docx.DecodeWithin data) ≡ ⟨limit: ⟨⟩⟩
```

For the following codecs, `Encode` returns `bytes`. Supply a total extraction budget from 0 to 67108864 bytes on the left of `DecodeWithin`. A budget violation returns `limit`. An unexpected package layout can return `invalid` or a diagnostic from the underlying ZIP or XML reader. The readers inspect selected local parts and do not follow external references. They do not validate every part of a publication.

| Module | Writer input | Reader result and scope |
| --- | --- | --- |
| `std.formats.docx` | One string per paragraph | `paragraphs` from `w:t` runs in `word/document.xml` |
| `std.formats.pptx` | Up to 256 text slides | `slides` in presentation order, using relative `slides/` targets and newline-separated drawing paragraphs |
| `std.formats.odt` | One string per paragraph | `paragraphs` from `text:p` in the text body |
| `std.formats.ods` | Rectangular text matrix, up to 65536 cells | `matrix` from one sheet of explicit string cells. Repeated rows, repeated cells and formulas are rejected. |
| `std.formats.odp` | One string per slide | `slides` with the paragraphs of each drawing page joined by newlines |
| `std.formats.epub` | A record with `title`, `identifier`, `language`, `modified` and `paragraphs` | `book` with title and paragraphs from the fixed `EPUB/book.opf` and `EPUB/chapter.xhtml` paths |

Use nonempty text vectors of at most 65536 elements unless a smaller limit is given. Supply XML-compatible text. OpenDocument uses plain character data and does not model explicit space runs, tab stops or embedded fields. EPUB emits a navigation document and one spine item. The publisher supplies a valid language tag, unique identifier and UTC modification time. The writer checks the `YYYY-MM-DDThh:mm:ssZ` shape only.

## Produce a printable document

Pass a record with a nonempty `pages` vector to `std.formats.pdf.Encode`. Each page has an `items` vector of drawing or navigation records. Box records whose shapes differ. The writer returns `bytes` for a PDF 1.7 document with a shared resource dictionary, a page tree, a classic cross-reference table and a trailer.

```hapanta
"Link two pages in a compressed report" ⊨
    title ← ⊂ ⟨kind: "text", text: "Results", x: 24, y: 54, size: 20, color: 70‿220‿480⟩
    jump ← ⊂ ⟨kind: "link", href: "#summary", x: 24, y: 32, width: 90, height: 26⟩
    cover ← ⊂ ⟨items: title‿jump⟩
    target ← ⊂ ⟨kind: "destination", id: "summary", y: 24⟩
    rule ← ⊂ ⟨kind: "line", x: 24, y: 64, x2: 400, y2: 64, weight: 2⟩
    sheet ← ⊂ ⟨orientation: "landscape", items: target‿rule⟩
    marks ← [⟨title: "Summary", depth: 0, id: "summary"⟩]
    meta ← ⟨title: "Quarterly results", author: "Sales"⟩
    book ← ⟨pages: cover‿sheet, metadata: meta, outlines: marks⟩
    ⟨bytes: data⟩ ↞ std.formats.pdf.Encode book
    b"%PDF-1.7" ≡ 8 ↑ data
    (std.formats.pdf.Encode book ∪ ⟨pages: [cover]⟩) ≡ ⟨unresolved: "#summary"⟩
```

Coordinates start at the upper left and increase rightward and downward. One point has `units` subdivisions. Select 1, 10, 100 or 1000 for the whole document. Distances are integers in those units. The default is 1. Each page defaults to 612 by 792 points. Set `width` and `height` in document units and optionally choose `orientation` of `"portrait"` or `"landscape"` to order the dimensions. The default `"given"` keeps their order. The writer allows content outside the page. Clip or lay it out before encoding.

| Item kind | Fields and behavior |
| --- | --- |
| `"text"` | `text`, baseline `x` and `y`, zero-based `face`, `size` and RGB `color`. Defaults are the origin, face zero, 12 points and black. |
| `"line"` | From `x`, `y` to `x2`, `y2`. Set `stroke` and `weight`. |
| `"rect"` | `x`, `y`, positive `width` and `height`. Supply `fill`, `stroke` or both. |
| `"path"` | A vector of `steps`. Begin with `⟨kind: "move", points: x‿y⟩`. A `"line"` takes two coordinates. A cubic `"curve"` takes two control points and an endpoint in one six-element vector. `"close"` joins the subpath to its start. |
| `"image"` | Zero-based `image` index, `x`, `y`, `width` and `height`. Supply the pixel data once in the document's `images` vector. |
| `"destination"` | Unique `id` of 1–127 UTF-8 bytes without NUL and optional `x` and `y`. |
| `"link"` | Rectangle and `href`. Prefix a destination ID with `#` or supply an HTTP, HTTPS or mailto address. |

Each RGB component is an integer from 0 to 1000. The default outline is one point in black. A filled shape has no stroke unless requested. Image records contain `width` and `height` in pixels, `channels` of 1 for grayscale or 3 for RGB and `bytes` in top-down, tightly packed 8-bit rows. Provide exactly `width × height × channels` bytes.

The default `fonts` is `["Helvetica"]`. Supply boxed TrueType byte vectors to embed selectable Unicode. The writer assigns character IDs per face and emits both an outline map and a UTF-16 text map. A built-in face takes printable ASCII. Use Helvetica or Courier with optional `-Bold`, `-Oblique` or `-BoldOblique`, or Times-Roman, Times-Bold, Times-Italic or Times-BoldItalic. Select a face for each run before drawing. The writer maps scalars directly and does not perform script shaping or bidirectional layout.

Set `subset` to `false` to embed entire fonts. The default subsets each eligible face and embeds the entire face if its permissions forbid subsetting. A prohibited outline embedding yields `denied`. Missing characters yield `missing` with their scalar numbers. A face can map up to 65,535 distinct characters. `compress` defaults to `true` and uses the library's zlib codec for content, maps, fonts and images.

Use preorder `outlines` records with `title`, `id` and `depth`. Start at zero and descend by at most one level per item. Child branches start folded. `metadata` accepts `title`, `author`, `subject`, `keywords` and `creator` as text. Duplicate destinations, unresolved targets and invalid items produce `duplicate`, `unresolved` or `invalid`. Invalid drawing items identify a zero-based page and item index.

For a short listing, the same writer accepts 1–48 lines of up to 84 printable ASCII characters each. That input produces one letter-sized PDF 1.4 page in Courier.

## Lay out text and pages

`std.text.layout` takes measured advances as values. Use one integer unit throughout a paragraph. Supply one advance per Unicode scalar, including zeroes for combining marks. Box runs when their lengths differ.

```hapanta
"Wrap two styles and keep a heading with its first line" ⊨
    a ← ⊂ ⟨text: "aa ", height: 12, advances: 5‿5‿3⟩
    b ← ⊂ ⟨text: "bb", height: 14, advances: 7‿7⟩
    ⟨measured: m⟩ ↞ std.text.layout.Measure a‿b
    ⟨lines: rows⟩ ↞ m std.text.layout.Wrap ⟨width: 18⟩
    rows.width ≡ 10‿14
    (m std.text.layout.Align ⟨line: rows[1], width: 18, align: "center"⟩).positions ≡ 2‿9‿16
    head ← ⊂ ⟨height: 8, keep: true⟩
    body ← {⊂ ⟨height: ⍵⟩}¨ rows.height
    plan ← std.graphics.layout.Paginate ⟨height: 21, blocks: ([head] , body)⟩
    plan.pages.starts ≡ 0‿2
```

`Measure` returns total `width`, maximum `height`, per-scalar `advances` and `heights`, a cumulative `prefix` and the `starts` and `ends` of the input runs. `Breaks text` reports `soft`, `hard` and `clusters` as scalar ends. Its `spaces` vector gives the subset of soft breaks at removable separators. `Wrap` respects graphemes and treats CRLF as a single break. CR, LF, vertical tab, form feed, next line, line separator and paragraph separator force breaks. It may also break at horizontal spaces, tabs, zero-width spaces, visible hyphens and between adjacent ideographs. Figure spaces and no-break spaces stay with their words. The algorithm preserves spacing within a line and skips the complete run of spaces at a chosen break. Set `spacesOnly` to preserve punctuation or `split` to allow emergency breaks at grapheme boundaries. A line covers `start` through `stop` exclusive. Resume at `next` to skip a separator. `tooWide` identifies a token that cannot fit. `Align` accepts `"left"`, `"right"`, `"center"` and `"justify"`. It returns scalar positions including the final advance.

`m std.text.layout.Fit ⟨size, minimum, maximum, width, height⟩` scales measured dimensions proportionally and returns the largest integral `size` that fits or `tooSmall`. `m std.text.layout.Ellipsize ⟨width, marker⟩` takes a separately measured marker. Read `shortened.text`, `shortened.width` and the retained scalar end `shortened.stop`.

`std.graphics.layout.Columns ⟨minimum, preferred, width⟩` distributes all units by preferred growth, returning `widths` or `tooNarrow`. `Table ⟨widths, heights, x, y, padX, padY⟩` takes outer column widths and a row-by-column matrix of content heights. `table.x` and `table.y` are content origins per column and row. `table.widths` excludes padding. `table.heights` includes it. Origins and padding default to zero. `Flow ⟨heights, gaps, top, limit⟩` stacks heights with optional leading gaps, a starting position and an optional final bound. It returns `flow.positions` and `flow.end` or `overflow` with an index.

`Paginate` uses an integer `height` per page and ordered `blocks`. Every block has an indivisible `height`. `gap` applies before a block except at the top. Set `keep` for a heading, `breakBefore` or `breakAfter` to force a new page and `penalty` to discourage a break after a block. For a table, set `header` to its measured height on each row and `first` on the first row. The same height is reserved again when a continuation starts a page. Supply one block per line of a splittable paragraph with one-based `line` and total `lines`. Specify `orphans` and `widows` on the page plan. Both default to one.

The solver minimizes the sum of `pageCost`, the chosen break penalty and `whitespace` times squared unused space. The defaults are 0 and 1 for the two weights. `lastPercent` scales the last page's space cost and defaults to 35. `pages.starts` and `pages.ends` give half-open block ranges. `pages.next` gives the selected end for each suffix, or `¯1` where a suffix cannot start at the top of a page. `pages.cost` is the total. `pages.used` reports the occupied height of each page. For each block, `pages.gaps` and `pages.headers` give the leading gap and header height to draw. A page starts with zero gap and a table continuation repeats its header. `tooTall` identifies an oversized block. `infeasible` identifies an unsatisfiable group of constraints.

## RTF and LaTeX

`std.formats.rtf.Encode` escapes Unicode paragraphs as RTF with signed UTF-16 control words. `std.formats.latex.Write` produces `source` for a UTF-8 article, escaping special characters and rejecting control bytes below 32. RTF and LaTeX accept 1 to 65536 paragraphs. `std.formats.rtf.Decode` extracts `paragraphs` from up to 1 MiB of flat RTF with ASCII literals and one fallback byte per Unicode unit. It rejects nested groups and unfamiliar controls. PDF and LaTeX support generation only. Typesetting and rendering remain with the caller.

## Select HTML content

```hapanta
"Select a class inside a particular section" ⊨
    ⟨parsed: root⟩ ↞ std.formats.html.Parse b"<MAIN id=box><p class='note'>Check &amp; save<br></p></MAIN>"
    ⟨nodes: found⟩ ↞ "main#box p.note" std.formats.css.Select root
    (std.formats.xml.Text found[0]) ≡ "Check & save"
    (std.formats.html.Write found[0]) ≡ b"<p class=\"note\">Check &amp; save<br></p>"
```

`html.Parse` takes up to 1 MiB of UTF-8. Use one balanced root, explicit end tags, ASCII names, quoted or unquoted attributes, comments and HTML void elements. It accepts a leading HTML doctype, numeric character references, the five XML entities and `&nbsp;`. The resulting XML cursors retain mixed content. `html.Write` serializes a parsed element to UTF-8 with normalized names and quoted attributes. Browser error recovery, foreign content and raw-text modes are outside this profile.

`css.Parse` accepts up to 256 KiB of text. It returns `rules` as boxed records with a selector and ordered declarations. `selector std.formats.css.Select root` includes the root in its search. Combine type or universal selectors with one ID and classes. Whitespace selects descendants. The parser accepts up to 32 components per selector. It does not evaluate at-rules, selector lists, pseudo-classes or the cascade.

## Read and edit Markdown

`std.formats.markdown.Parse` returns a `document` with a vector of boxed `blocks`. `Inline` returns boxed `spans` for a single fragment. Each accepts up to 16 MiB of UTF-8. Both are pure, with no HTML output. Offsets count Unicode scalars from zero and all stops are exclusive.

```hapanta
"Change a link without losing the label's formatting" ⊨
    input ← "See [**API**](encodings.md)"
    raw ← std.formats.markdown.Inline input
    link ← (std.formats.markdown.Links raw)[0]
    (text ⊥ (std.text.Scalars input)[link.hrefStart…link.hrefStop]) ≡ "encodings.md"
    updated ← (⊃ raw.spans[1]) ∪ ⟨href: "interchange.md"⟩
    result ← std.formats.markdown.Write ⟨spans: raw.spans[0]‿(⊂ updated)⟩
    result.source ≡ "See [**API**](interchange.md)"
```

Every block records `kind`, `start`, `stop`, `line` and `endLine`. Parsed blocks retain source `lines` and `endings` for lossless edits. Use the same records with `Write` to produce `source`. For a new tree, supply `blocks` with the fields below and omit source trivia. Newly authored blocks use LF. Add a `"blank"` block wherever a blank line is required.

| Block kind | Editable fields |
| --- | --- |
| `"heading"` | `level` from 1 to 6 and `title`. Parsed headings also expose `part.spans` and `setext`. |
| `"paragraph"` or `"quote"` | One boxed entry per line in `items`, each with `text` or `spans`. |
| `"list"` | `items` with `marker`, `depth`, optional `task` marker and content as above. Parsed items expose `ordered`, `ordinal`, `checked`, `indent`, `parent` and `continuation`. Parent indices refer to items in that list. |
| `"fence"` | `code` and optional `info` and `marker`. `language` is the first word of the info string. `closed` distinguishes a recognized closing delimiter from end of input. |
| `"table"` | `align` per column, one of `"left"`, `"right"`, `"center"` and `"none"`. Each boxed entry of `rows` has boxed `cells` with text or spans. The first row contains the headers. `dashes` preserves the original separator widths. |
| `"definition"` | Reference `label` and `href` with an optional `title`. |
| `"blank"` or `"rule"` | No additional fields required. |

Span kinds include `text`, `escape`, `code`, `emphasis`, `strong`, `strike`, `link`, `image` and `autolink`. Read `value` for the content, `raw` for the lexeme and `children` for formatted content. Set `href` to retarget a link. A replaced enclosing text field takes precedence over changes inside it. Use `children` on a newly authored emphasis or link to nest styles. Brackets inside code spans and parentheses inside quoted titles do not close a link. An incomplete authored tree yields `invalid`. The inline grammar treats unmatched delimiters and material below twelve nested levels as literal text.

`Headings document` returns a vector with `level`, `title`, `text`, `slug`, `line`, `block`, `start`, `stop` and `parent`. The title retains inline syntax. The slug uses the visible text, excluding link destinations and titles. Each parent is the index of the nearest earlier heading of smaller level or `¯1` for a root. `Slug title` lowercases Unicode, retains letters, decimal digits, hyphens and underscores, replaces each ASCII space with one hyphen and drops everything else. The caller handles duplicate IDs.

`Links` accepts a document or an inline result. It reports direct destinations and references in source order, including links inside formatting and table cells. Each entry has `label`, `href`, `title`, `reference` and source positions. Reference keys use Unicode case folding and collapse whitespace. The first definition wins. `hrefStart` and `hrefStop` point to the destination in the definition or inline target. An unresolved explicit reference has an empty destination and offsets of `¯1`. Code spans and fences contribute no links.

`Render` accepts up to 256 KiB of XML-compatible source and returns `html`. It uses this same tree for headings, lists, task boxes, tables, quotations, links and inline styles. It escapes raw HTML and restricts generated link and image targets to HTTP(S) and fragments. The grammar is a documented subset. Lazy block quote continuations and full CommonMark or GFM conformance are outside its scope.

[Markdown cases](../../../../library/tests/cases/formats/markdown.hap) · [Layout cases](../../../../library/tests/cases/graphics/layout.hap) · [Document integration checks](../../../../compiler/tests/app/structured_publishing_test.go) <!-- checkout -->

[Publication cases](../../../../library/tests/cases/formats/publications.hap) · [Interoperability tests](../../../../compiler/tests/app/publishing_formats_test.go) <!-- checkout -->
