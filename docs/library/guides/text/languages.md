# Parse source and work with multilingual text

[Library](../../README.md) · [Guides](../README.md) · [std.parse](../../modules.md#parse) · [std.text](../../modules.md#text) · [Text packages](../../packages.md#text)

The parser and text operations work on supplied values without file, network or system locale access. All source spans use zero-based Unicode scalar offsets and exclude the stop position.

## Match a grammar

```hapanta
"Capture the operands of an expression" ⊨
    rules ← "sum = value { '+' value }; value = 'x' | '雪';"
    ⟨grammar: g⟩ ↞ std.parse.grammar.Parse rules
    ⟨parsed: tree⟩ ↞ g std.parse.peg.Parse "x+雪"
    tree.kind ≡ "sum"
    tree.stop = 3
    3 = ≢ std.parse.ast.Walk tree
    (g std.parse.peg.Parse "x+") ≡ ⟨mismatch: 1⟩
```

Write one or more `name = expression ;` productions. The first is the start rule. Adjacency or a comma sequences terms. Parentheses group, square brackets make a group optional and braces repeat it. Use single or double quotes for literal text, including an explicit empty string for an empty match. A dot consumes one scalar. The postfix operators `?`, `*` and `+` indicate optional, zero or more, and one or more. Prefix `&` and `!` test the next expression without consuming input. Postfix operators bind first.

Both `|` and `/` try alternatives in order. A successful alternative commits, and repetition is greedy. Whitespace in grammar source separates tokens. Whitespace in the input must match explicitly. This EBNF subset omits character classes, semantic actions and comments. Duplicate definitions, unresolved names and malformed productions return `invalid` with an offset.

```hapanta
"Compose an expression without grammar source" ⊨
    start ← std.parse.combinator.Literal "a"
    tail ← std.parse.combinator.Many std.parse.combinator.Literal "b"
    pattern ← std.parse.combinator.Sequence [⊂ start ⋄ ⊂ tail]
    (pattern std.parse.peg.Parse "abb").parsed.stop = 3
```

`Sequence` and `Choice` take vectors of boxed expressions. `Ref` names a rule in a grammar with parallel `names` and boxed `rules` vectors. A single expression gets an implicit `root` rule. `std.parse.peg.Parse` requires complete input. It returns `parsed` with a node for each successful named invocation, `mismatch` with a scalar offset, `invalid` on left recursion, unknown references or stalled repetition, and `limit` on exhausted work. A failed alternative restores its input position and captures. The budgets are 4,096 grammar tokens, 24 group levels, 256 active parser frames and 200,000 interpreter steps.

## Inspect source locations

`Position` and `Render` accept a scalar offset up to and including the end of the source. They count lines and columns from one. CRLF counts as one break. Bare CR and LF also start a line. `Render` preserves tabs before the caret. Convert offsets to the client's negotiated position encoding when sending editor diagnostics.

`std.parse.lexer.Scan` returns `tokens` with `kind`, `value`, `start` and `stop`. It recognizes ASCII names including underscores, decimal integers, quoted strings, and individual symbol scalars. Strings support escaped quotes, backslash, `\n`, `\r` and `\t`. It skips ASCII spaces, tabs and line breaks. Invalid control characters or escapes return `invalid`. The scanner accepts up to 1,048,576 scalars and 65,536 tokens.

Supply `std.parse.ast.Node` with a nonempty `kind`, `start`, `stop` and `children` containing boxed nodes. It checks ordered, non-overlapping child spans inside the parent. `Walk` returns boxed nodes in preorder.

```hapanta
"Locate the first unexpected scalar" ⊨
    source ← "let\n雪?"
    (source std.parse.diagnostic.Position 5).position.column = 2
    issue ← ⟨offset: 5, message: "unexpected"⟩
    (source std.parse.diagnostic.Render issue).rendered ≡ "2:2: unexpected\n雪?\n ^"
```

Positions accept the end of input. Lines start at one after each LF, and columns count scalars from one. The caret preserves tabs. For display cell widths use `std.text.width.Measure`.

## Find and rank text

```hapanta
"Find documents that contain both query terms" ⊨
    index ← std.text.search.Index "cat sat"‿"sat cat cat"‿"cat"
    hits ← index std.text.search.Find "CAT sat"
    hits.document ≡ 1‿0
    hits.score ≡ 3‿2
    "*at" std.text.glob.Match "cat"
```

`Index` takes a vector of documents. It segments words, discards whitespace and segments starting with ASCII punctuation other than underscore, folds case and normalizes to NFC. Non-ASCII symbols may remain searchable. The sorted parallel arrays `terms`, `documents` and `positions` store one occurrence per row. Positions count indexed terms within a document. `Find` requires all distinct terms and orders by total frequency, breaking ties by document index. An empty query produces no hits.

`query std.text.fuzzy.Rank candidates` returns the original `word`, `index` and folded Levenshtein `distance` in increasing distance order. Ties retain input order. `std.text.stem.English` folds case and applies English plural, past-tense and progressive suffix rules to ASCII words. It is a heuristic and does not consult a dictionary. Stemming is opt-in. `pattern std.text.glob.Match word` matches the entire string. `?` consumes one scalar and `*` consumes any number, including slashes. Filesystem globbing applies that rule separately to each segment and gives `**` its directory meaning.

## Escape or filter HTML

`std.text.markup.Escape` returns `escaped` for XML-compatible text and encodes both quote characters. `std.text.markup.Sanitize` accepts the [balanced HTML profile](../formats/publishing.md#select-html-content) as UTF-8 bytes and returns `html` as text. It rebuilds only `p br div span em strong i b ul ol li pre code blockquote`. It drops attributes, comments and every other subtree. Malformed input and unsupported raw-text elements can fail parsing. Use the result only as an HTML body fragment. JavaScript, CSS, URL and attribute contexts require their own policies.

## Convert legacy encodings

```hapanta
"Read a legacy Euro sign" ⊨
    ("windows-1252" std.text.encoding.Decode [128u8]).decoded ≡ "€"
    ("iso-8859-1" std.text.encoding.Encode "€") ≡ ⟨unmappable: 0⟩
```

Use these exact names on the left of `std.text.encoding.Encode` or `Decode`. Encoding returns `bytes` or `unmappable` with a scalar offset. Decoding returns `decoded` or `invalid` with the offending sequence's starting byte offset. Unknown names return `unsupported`.

| Names | Behavior |
| --- | --- |
| `windows-1252`, `iso-8859-1` through `iso-8859-11` and `iso-8859-13` through `iso-8859-16` | Single-byte pages. Unassigned slots fail. |
| `shift-jis`, `big5`, `euc-kr`, `gb18030` | Use [WHATWG character indexes](https://encoding.spec.whatwg.org/#indexes) for pair mappings and GB18030 ranges. Preserve scalar identity when encoding. Duplicate encodings need not reproduce the original bytes. The Big5 decoder handles four two-scalar mappings. Encoding works one scalar at a time. |
| `utf-32le`, `utf-32be` | Preserve a leading U+FEFF. Reject surrogate values, values above U+10FFFF and short units. |
| `utf-32` | Emit a big-endian signature and consume one initial signature on input. Default to big endian. |

The [table generator](../../../../tools/publisher/data/texttables.hap) pins the input files by digest. <!-- checkout -->

## Reorder a single line

`mode std.text.bidi.Reorder word` accepts `"ltr"`, `"rtl"` and `"auto"`. Its `visual` record contains display `text`, logical embedding `levels`, a visual-to-logical scalar permutation in `indices` and paragraph `base`. Automatic direction uses the first strong character or defaults to left-to-right.

This is an implicit-direction subset of the [Unicode bidirectional algorithm](https://www.unicode.org/reports/tr9/). It resolves paired brackets, weak and neutral types, reverses level runs and mirrors mapped characters using Unicode 18 data. Explicit embedding and isolate controls, boundary neutrals and hard separators return `unsupported`. Lines longer than 8,192 scalars or more than 63 pending opening brackets return `limit`. Combining-mark placement, glyph shaping and multi-line layout remain outside this operation. Keep the logical string for storage and editing.
