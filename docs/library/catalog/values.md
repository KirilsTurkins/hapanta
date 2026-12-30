# Numbers, bytes, text, paths and time

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#math) · [Common contract](../maintainers/contracts.md) · [Formats](formats.md)

Use the built-in scalar forms and ordinary arrays. A byte sequence has form `u8[·]`. A text is atomic. An instant, a civil date and an interval answer different questions. Numeric precision and text units belong at the point where a decision becomes observable.

For the difference between civil dates, instants and network time, see [dates and calendars](../guides/time/calendars.md).

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| bytes.hash.operations | core/hashing | B | - | pure | Start Feed Finish Sum |
| math.number.fused | math/numbers | A | - | pure | Fma |
| math.number.convert | math/numbers | F | - | pure | Convert |
| math.number.parse | math/numbers | F | text.units | pure | Parse |
| math.number.round | math/numbers | B | - | pure | Round |
| math.number.float | math/numbers | B | - | pure | Classify Next |
| math.scalar | math/functions | B | math.number.fused | pure | Sin Cos Tan Atan2 SinCos Expm1 Log1p Hypot |
| bytes.fixed | core/bytes | A | math.number.convert | pure | ReadBig ReadLittle UnpackBig UnpackLittle PackBig PackLittle ReadBig16 ReadLittle16 WriteBig16 WriteLittle16 |
| bytes.base | core/bytes | B | math.number.convert text.units | pure | Hex HexUpper Unhex Base64 Unbase64 |
| bytes.url | core/bytes | B | bytes.base | pure | Base64Url Unbase64Url |
| text.show | text/unicode | A | - | pure | Show |
| text.join | text/unicode | A | - | pure | Join |
| text.units | text/unicode | F | - | pure | Scalars FromScalars Utf8 FromUtf8 |
| text.words | text/unicode | A | text.units | pure | Words Trim |
| text.clusters | text/unicode | A | text.units | pure | Graphemes |
| text.unicode | text/unicode | B | text.units | pure | Normalize FoldCase |
| text.search | text/unicode | B | text.units | pure | Split Find Replace |
| text.case | text/unicode | D | text.units | pure | Upper Lower |
| text.title | text/unicode | D | text.case text.segment.words text.join | pure | Title |
| text.repeat | text/unicode | B | text.units | pure | Repeat |
| text.padding | text/unicode | B | text.repeat text.clusters | pure | PadLeft PadRight |
| text.edges | text/unicode | B | text.fields text.units | pure | RemovePrefix RemoveSuffix SplitN |
| text.segment.words | text/unicode | B | - | pure | Words |
| text.segment.sentences | text/unicode | B | - | pure | Sentences |
| text.width.cells | text/unicode | B | text.clusters text.units | pure | Measure |
| text.width.lines | text/unicode | B | text.width.cells text.fields text.join | pure | Wrap |
| text.layout.runs | text/layout | B | text.join text.units | pure | Measure |
| text.layout.breaks | text/layout | B | text.units text.clusters | pure | Breaks |
| text.layout.lines | text/layout | B | text.layout.runs text.layout.breaks text.units | pure | Wrap Align Fit Ellipsize |
| parse.lexer.operations | text/parsing | B | - | pure | Scan |
| parse.combinator.operations | text/parsing | B | - | pure | Literal Ref Sequence Choice Many |
| parse.grammar.operations | text/parsing | B | parse.lexer.operations parse.combinator.operations | pure | Parse |
| parse.peg.operations | text/parsing | B | parse.ast.operations | pure | Parse |
| parse.ast.operations | text/parsing | B | - | pure | Node Walk |
| parse.diagnostic.operations | text/parsing | B | text.show | pure | Position Render |
| text.glob.operations | text/patterns | B | text.units | pure | Match |
| text.fuzzy.operations | text/distance | B | text.unicode text.distance.scalar | pure | Rank |
| text.stem.operations | text/language | B | text.unicode text.units | pure | English |
| text.search.operations | text/language | B | text.segment.words text.unicode text.units text.words algorithm.search.bounds | pure | Index Find |
| text.bidi.operations | text/unicode | B | - | pure | Reorder |
| text.distance.scalar | text/distance | B | text.units | pure | Levenshtein DamerauLevenshtein JaroWinkler |
| text.fields | text/unicode | B | text.search text.units | pure | StartsWith EndsWith Cut Lines FindAll |
| time.timestamp.wire | time/internet | D | calendar.zones text.fields text.join text.show text.units | pure | Parse Format Instant ParseExtended FormatExtended |
| time.tzif.wire | time/zones | B | text.units text.search text.join text.show bytes.fixed | pure | Decode Encode Rules |
| time.maildate.wire | time/internet | D | calendar.days text.unicode text.units text.words text.show text.join text.search | pure | Parse Format |
| calendar.icalendar.wire | formats/organizer/calendar | D | calendar.wire time.timestamp.wire text.unicode text.units text.fields text.join | pure | ParseLine FormatLine Parse Format Escape Unescape ParseDateTime EncodeParameter DecodeParameter Recurrence Schedule Availability |
| time.scale | time/clock | A | - | pure | instant duration Add Difference |
| time.unix | time/clock | B | time.scale | pure | FromUnixMilliseconds UnixMilliseconds |
| time.wire | time/clock | B | time.scale text.units text.join text.show | pure | ParseInstant FormatInstant |
| time.clock | time/clock | C | time.scale | clock | Now |
| time.timer | time/clock | C | time.scale | timer | Frequency Counter Measure Sleep |
| calendar.date | time/civil | D | - | pure | date |
| calendar.civil | time/civil | D | calendar.date time.scale | pure | dateTime AtOffset |
| calendar.days | time/civil | D | calendar.date | pure | AddDays AddMonths DaysBetween Weekday MonthLength |
| calendar.wire | time/civil | D | calendar.date text.units text.show text.join | pure | ParseDate FormatDate |
| calendar.zones | time/civil | D | calendar.civil algorithm.search.bounds | pure | InZone Resolve |
| math.random.sequence | math/random | B | array.cells | pure | Seed Take Split |
| math.random.sampling | math/random | B | math.random.sequence | pure | Choice Shuffle Sample Weighted |
| math.random.reservoir | math/random | B | math.random.sequence | pure | Reservoir Feed |
| io.path.relative | system/paths | B | text.units text.search | pure | Relative Parts Append |
| io.path.names | system/paths | B | io.path.relative text.join | pure | Name Parent Stem Extension WithExtension Render |
| io.path.resolve | system/paths | B | io.path.relative text.search text.units | pure | Resolve |

## Example · Decode before narrowing

A device stores a counter in two big-endian bytes. Read the field at its wire width, then decide whether the destination can represent it.

```hapanta
"An intact field can exceed the destination range" ⊨
    bytes ← 1u8‿44u8
    ⟨read: counter⟩ ↞ u16 std.bytes.ReadBig bytes
    (⊥ counter) ≡ 300
    (u8 std.math.number.Convert counter) ≡ ⟨range: ⟨⟩⟩
    (u16 std.bytes.ReadBig 1 ↑ bytes) ≡ ⟨wrongSize: 1⟩
```

The complete field contains 256 plus 44. Reading a truncated field and attempting to narrow a valid 300 give different replies. Check framing before choosing whether to reject a particular counter.

## Numeric choices

| Public call | Result and boundary |
| --- | --- |
| `std.math.Sin x`, `std.math.Cos x`, `std.math.Tan x` | Angles in radians, with a result of the same width and shape. Sine and tangent preserve signed zero. Cosine of either zero is one. Infinity and NaN give NaN. |
| `std.math.SinCos x` | A record with `sin` and `cos` fields, each with the input shape. |
| `y std.math.Atan2 x` | Angle of the point `(x,y)` in radians in `[−π,π]`. Equal-width floats lift over agreeing frames. On the negative x-axis the sign of a zero y selects −π or π. For two zeros the sign bit of x still selects the side of the origin. A NaN argument gives NaN. |
| `std.math.Expm1 x` | Compute exp(x) − 1 at the input width. Preserve signed zero. Negative infinity gives −1. Positive infinity and positive overflow give positive infinity. |
| `std.math.Log1p x` | Compute ln(1+x) at the input width. Preserve signed zero. At −1 return negative infinity, below −1 return a NaN and at positive infinity return positive infinity. |
| `x std.math.Hypot y` | Equal-width `f32` or `f64` components. Compute a nonnegative hypotenuse at that width. The scalar equation lifts over agreeing arrays. Either infinity gives positive infinity even with a NaN partner. Other NaN inputs propagate. Two zeros give positive zero. |
| `std.math.number.Fma ⟨x,y,add⟩` | All three fields are scalar floats of the same width. For `f32` the equation computes `x‿1f32 ∑ y‿add`, with the corresponding unit for `f64`. Round the result once. A valid form in any field predicts the result form. |
| `target std.math.number.Convert x` | A scalar numeric target form and one numeric cell → `converted` with a target scalar, or one of `range`, `inexact`, `nonfinite` with unit. The equation lifts over arrays and preserves labels. A fraction outside the target range gives `range` before testing precision. Nonfinite inputs give `nonfinite`. Losing the sign of zero gives `inexact`. Use `target ⍕ x` when only the first mismatch matters. |
| `target std.math.number.Parse input` | Read one complete ASCII decimal text or positional byte vector. An integer target (`ℤ` or any fixed width) accepts an optional `-` and one or more digits, including leading zeroes. A float (`f32` or `f64`) also accepts one decimal point anywhere among or beside the digits, followed by an optional `e` or `E`, optional sign and exponent digits. Return `number`, `invalid` for syntax or `range` for overflow or a nonzero value rounding to zero. |
| `mode std.math.number.Round q` | One exact rational → exact integer. Modes `"floor"`, `"ceiling"`, `"towardZero"`, `"nearestEven"`, `"nearestAway"`. The last two choose the nearest integer and break ties toward the even integer or away from zero respectively. An unknown policy is a precondition fault. Scale to the required unit first. |

Conversion checks the category, then the target's finite range, then exact representability. In this conservative contract `Convert` rejects all nonfinite input, even when the target supports infinity. A float converted to an exact form contributes the exact mathematical value of its binary representation. Losing the sign of a negative zero is `inexact`. Preserve that sign between float widths. `flag` is outside this numeric domain. For an array of conversions, each alternative is a cell. No successful conversion silently promotes neighboring cells.

| Check | Expected answer |
| --- | --- |
| `u8 std.math.number.Convert 255` versus `256` | `converted` with `255u8` versus `range` |
| `ℤ std.math.number.Convert 1r3` | `inexact` |
| `f32 std.math.number.Convert 16777217` | `inexact` |
| `"nearestEven" std.math.number.Round ¯5r2` | `¯2` |
| `"nearestAway" std.math.number.Round ¯5r2` | `¯3` |
| `ℤ std.math.number.Parse "-004"` versus `"¯4"` | `number` with `¯4` versus `invalid` |

`Parse` rounds directly to the requested width. A decimal just above the exact midpoint between two adjacent `f32` values can round to that midpoint in `f64`. Parsing once at the destination width keeps the distinction. The sign of a floating zero is preserved.

For floating targets `Parse` rounds once to the target width, to nearest with ties to even. A zero significand preserves its sign for every valid exponent. Spaces, leading `+`, underscores, non-ASCII digits, hexadecimal, infinities and NaNs are invalid. [Go tests](../../../compiler/tests/app/decimals_test.go) compare raw bits with an independent exact rational conversion on both sides of halfway values.

`Classify` returns `"nan"`, `"infinity"`, `"-infinity"`, `"zero"`, `"-zero"`, `"subnormal"` or `"normal"` per floating cell. `x Next y` gives the adjacent representable number toward `y`, preserving width. Equal values take the target sign, including zero. If either operand is a NaN, the first NaN keeps its sign and payload with the quiet bit set. Use `⋆`, `√` and `⍟` directly for their existing meanings. The [Hapanta equations](../../../library/packages/math/functions/exponential.hap) for `Expm1` and `Log1p` preserve `f32` or `f64`, including the shape of an empty array. A NaN input gives a NaN. The current [accuracy tests](../../../compiler/tests/app/elementary_test.go) allow at most one representable step from the rounded reference for nonzero finite results, with the same bits at every instruction ceiling. Zeros, infinities and NaN classification are checked separately. This is a tested target, with no claim of correct rounding for every input. The [trigonometric](../../../compiler/tests/app/trig_test.go) and [quadrant](../../../compiler/tests/app/angles_test.go) tests use the same target. The [implementation guide](../../implementation/optimizations.md#trigonometry-over-the-full-floating-range) explains the large-angle reduction. Decimal amounts can start with `ℤ` minor units or `ℚ` plus an explicit rounding point. Units, taxes and exchange rate policy belong in domain packages.

## Binary interchange

- `u32 std.bytes.ReadBig xs` and `ReadLittle` take a scalar fixed-width form and a positional byte vector. They return `⟨read: value⟩` of the requested type, or `⟨wrongSize: count⟩` when the input does not hold exactly one field. Signed fields use two's complement. The two floating formats preserve every bit, including NaN payloads.
- `i16 std.bytes.UnpackBig xs` and `UnpackLittle` read every field of that type, producing `⟨read: vector⟩`. An empty input gives an empty typed vector. An incomplete field gives `⟨wrongSize: count⟩` for the full input.
- `std.bytes.PackBig values` and `PackLittle` flatten a scalar or array of fixed-width numbers into an unpadded positional byte vector in element order. Use `⊤ values` to retain the original axes with an extra trailing byte axis.
- `std.bytes.ReadBig16 xs` and `ReadLittle16` accept **exactly** two positional bytes and return `⟨read: n⟩` with `n∷ℤ`, or `⟨wrongSize: count⟩`. A packet parser selects the two bytes after checking the frame. Widen before arithmetic. `1u8‿2u8` gives 258 or 513 respectively.
- `std.bytes.WriteBig16 n` and `WriteLittle16` accept an exact integer and yield `⟨written: bytes⟩` with two positional bytes or `⟨range: ⟨⟩⟩` outside 0 through 65535. Both round trips are exact. No native byte order is exported.
- `std.bytes.Hex` emits lowercase text. `Unhex` accepts either ASCII case, requires even length, rejects whitespace. `Base64` emits the standard alphabet with required padding and no wrapping. `Unbase64` accepts only canonical encodings, including zero unused bits. The two decoders yield `bytes` or `invalid` with unit. Empty byte vectors and empty text round-trip. For URL components use `std.bytes.Base64Url bytes` and `std.bytes.Unbase64Url text`. These use `-` and `_` at positions 62 and 63 and omit padding. The decoder rejects `=`, the standard alphabet's `+` and `/`, whitespace, lengths congruent to one modulo four and nonzero unused bits. See [RFC 4648](https://www.rfc-editor.org/rfc/rfc4648.html).

Use [the binary message](../../guides/examples.md#binary-messages) as the first fixture. Keep message framing, varints, bit fields, checksums and compression independent of byte order. None requires coupling this module to files or networks.

## Text has explicit units

See [Text processing](../guides/text/processing.md) for default casing, grapheme padding, bounded splits, segmentation, display cells and edit distances.

The release lock pins a Unicode version and its associated test data. Follow [UTF-8](https://www.rfc-editor.org/rfc/rfc3629.html), [Unicode normalization](https://www.unicode.org/reports/tr15/) and [default extended grapheme boundaries](https://www.unicode.org/reports/tr29/). An update that changes a result requires the [data upgrade procedure](../maintainers/evolution.md#versions-that-move-independently).

| Operation on `std.text` | Unit and contract |
| --- | --- |
| `Show x` | The named form of `⍕ x`. Whole value → diagnostic text. No reparsing, canonical key, localization or cross-release spelling guarantee. Redact handles and secrets. |
| `sep Join words` | Separator and vector of text → one text. Zero items give empty text. Preserve empty items. |
| `Scalars`, `FromScalars` | Text ↔ positional vector of `char`. Exact inverses. A character holds one Unicode scalar. The Hapanta equations use `char ⊥ word` and `text ⊥ letters`. |
| `Utf8`, `FromUtf8` | Text → positional bytes. Bytes → `decoded` with text or `invalid` with the first offending sequence's zero-based start byte. Reject overlong, truncated, surrogate and out-of-range sequences. Keep an initial U+FEFF as data. The decoder renames the two results of `text ⍕ bytes`. |
| `Trim`, `Words` | Use the Unicode White_Space ranges in [the Hapanta source](../../../library/packages/text/unicode/text.hap). `Trim` removes leading and trailing whitespace and preserves internal gaps. `Words` splits on runs and omits empty words. Whitespace alone gives an empty vector. |
| `Graphemes` | One text → positional vector of text segments. Joining with the empty separator recovers the original scalars. Grapheme count does not measure terminal columns or glyph width. |
| `formName Normalize s`, `FoldCase s` | Explicit NFC, NFD, NFKC or NFKD. Default full Unicode case folding without locale tailoring. No implicit normalization before or after folding. |
| `sep Split s` | Literal nonempty separator, leftmost nonoverlapping scalar matches, keep empty fields including at both ends. Rejoining with the same separator recovers `s`. |
| `needle Find s` | Literal nonempty pattern → `found` with the first zero-based scalar offset or `absent` with unit. |
| `Replace ⟨in,find,with⟩` | Same matching as Split. Replace every match once, without reprocessing inserted text. An optional nonnegative integer `limit` caps the number of replacements from the left. Zero leaves the input intact. The pattern must still be nonempty. |
| `prefix StartsWith s`, `suffix EndsWith s` | Compare exact text at the selected end. An empty prefix or suffix always matches. |
| `needle FindAll s` | Positional vector of every starting scalar offset, including overlapping occurrences. |
| `sep Cut s` | Stop at the first literal separator. Return `⟨cut: ⟨before,after⟩⟩` or `⟨absent: ⟨⟩⟩`. Neither side contains the matched separator. Either side can be empty. |
| `Lines s` | Split at CRLF, LF or CR. Preserve blank lines and an unterminated final line. A final break terminates the previous line. Empty input yields an empty text vector. |

`Split`, `Cut`, `Find`, `FindAll` and `Replace` require a nonempty delimiter or pattern. Use `Scalars` or `Graphemes` to segment text. For the sequence U+0065 U+0301 the counts are **3 bytes, 2 scalars, 1 grapheme**. It compares structurally unequal to U+00E9 until an explicit NFC conversion. A file decoder split between the two bytes of U+0301 must produce the same result as one-shot decoding.

## Source languages and retrieval

[Language tools](../guides/text/languages.md) describes the supported grammar, cursor units and limits. Parser trees contain half-open scalar spans. Ordered PEG alternatives commit on success. A zero-width repetition or left recursion returns `invalid`. Standalone globbing matches entire strings. Retrieval and fuzzy ranking preserve original document or candidate indices. Bidirectional reordering exposes the permutation separately from display text.

## Paths are values, directories confer authority

`std.io.path.Relative s` parses a portable nonempty relative path, yielding `relative` with a validated value or `invalid` with the offending scalar offset. Use `/` between segments. Reject empty segments, `.`, `..`, NUL, backslash, colon and leading or trailing slash. `std.io.path.Parts p` returns the exact text segments. `p std.io.path.Append segment` validates exactly one segment and returns the same alternatives with the offset relative to that segment. No current directory lookup, case folding, Unicode normalization, environment substitution or implicit URI decoding.

`std.io.path.Render p` joins the validated segments with `/`. `Name` returns the final segment. `Parent` returns `⟨relative: parent⟩` or `⟨absent: ⟨⟩⟩` for a single segment. A relative path has no spelling for the root.

`Stem` and `Extension` split only the final nonempty suffix. Leading dots and a trailing dot belong to the stem. An extension excludes the separating dot and is empty when there is no split. `p std.io.path.WithExtension suffix` replaces that suffix or adds one. Pass empty text to remove it. A dot, slash, backslash, colon or NUL in a supplied suffix gives `invalid` at its scalar offset.

```hapanta
"Only the final suffix changes" ⊨
    ⟨relative: p⟩ ↞ std.io.path.Relative "incoming/results.2026.csv"
    (std.io.path.Name p) ≡ "results.2026.csv"
    (std.io.path.Stem p) ≡ "results.2026"
    (std.io.path.Extension p) ≡ "csv"
    ⟨relative: q⟩ ↞ p std.io.path.WithExtension "json"
    (std.io.path.Render q) ≡ "incoming/results.2026.json"
    (std.io.path.Parent q) ≡ std.io.path.Relative "incoming"
    (std.io.path.Extension (std.io.path.Relative ".env").relative) ≡ ""
```

The directory capability itself represents the root. Host-specific names and device paths use explicit adapters. Validation does not prove containment. A [file provider](execution.md#files-and-output) must enforce traversal and link restrictions when opening, including under concurrent renames. A valid portable path can still be unavailable on a particular host.

## Time is a value until a clock is used

| Role | Contract |
| --- | --- |
| `std.time.instant` | Public form `⟨unixNanoseconds: ℤ⟩`. Origin is 1970-01-01 00:00:00 UTC on a timescale with 86,400 seconds per day. Negative values are valid. |
| `std.time.duration` | Public form `⟨nanoseconds: ℤ⟩`. Signed elapsed time. Calendar months vary in duration. |
| `t std.time.Add d`, `later std.time.Difference earlier` | Instant plus duration → instant. Difference of instants → duration. Exact inverses. |
| `std.time.ParseInstant s` | Entire text → `parsed` with an instant or `invalid` with unit. No system time zone. |
| `std.time.FormatInstant t` | `formatted` with canonical UTC text or `range` with unit outside the wire years. |
| `⎕ clock std.time.Now ⟨⟩` | `now` with an instant or `unavailable` with unit. A wall clock may jump. Never use a wall clock for a timeout. |
| `⎕ timer std.time.Frequency ⟨⟩` | `ticksPerSecond` with a positive ℤ or `unavailable` with unit. Query once for a sequence of readings from the same timer. |
| `⎕ timer std.time.Counter ⟨⟩` | `ticks` with a monotonic ℤ or `unavailable` with unit. Only differences within the same timer are meaningful. |
| `⎕ timer std.time.Measure work` | Read monotonic time around one performance. Return `measured` with `⟨reply,elapsed⟩` or `untimed` with the reply if the final sample fails. A failed initial sample returns `unavailable` before starting work. |
| `⎕ timer std.time.Sleep d` | Nonnegative duration. Return `slept` with unit after at least the requested interval, or `unavailable` with unit. Zero is valid. Cancellation follows scope rules. |

The initial wire profile is a restricted [RFC 3339](https://www.rfc-editor.org/rfc/rfc3339.html) spelling. Require a real Gregorian date with year 0001 through 9999, uppercase `T`, 24-hour time with seconds 00 through 59, optional one through nine fractional digits and either uppercase `Z` or a signed `HH:MM` offset with hours 00 through 23 and minutes 00 through 59. Reject unknown offset `-00:00`, leap-second spellings, excess precision and an offset that normalizes outside the supported years. Emit `Z`, trim trailing fractional zeroes and omit an empty fraction. A canonical wire round trip preserves the instant.

`1970-01-01T01:00:00+01:00` parses to zero. `1969-12-31T23:59:59.999999999Z` parses to minus one nanosecond. `2024-02-29` is a possible date. `2023-02-29` fails. Neither date alone specifies an instant.

### Calendar days and Unix milliseconds

A date is a civil day with no clock or zone. Work in the Gregorian years 0001 through 9999. The operations reuse the [timestamp calendar](../../../library/packages/time/civil/gregorian.hap). For instants that cross a daylight saving transition, first choose the local date in the intended zone.

| Call | Result |
| --- | --- |
| `std.calendar.ParseDate s` | Exactly ten characters in `YYYY-MM-DD` using ASCII digits. Return `⟨parsed: date⟩` or `⟨invalid: ⟨⟩⟩` for bad spelling or an impossible day. |
| `std.calendar.FormatDate d` | `⟨formatted: text⟩` with the same spelling. |
| `d std.calendar.AddDays n` | `⟨date: shifted⟩` after moving a signed number of calendar days. |
| `d std.calendar.AddMonths n` | `⟨date: shifted⟩` after moving directly to the target month. Clamp the original day once to that month's last valid day. |
| `a std.calendar.DaysBetween b` | `⟨days: n⟩` counts from `a` up to `b`. Earlier end dates give negative counts. |
| `std.calendar.Weekday d` | `⟨weekday: n⟩` with Monday 1 through Sunday 7. |
| `std.calendar.MonthLength d` | `⟨days: n⟩` for the month containing `d`. |

An invalid date record returns `⟨invalidDate: ⟨⟩⟩`. A shift outside the supported years returns `⟨range: ⟨⟩⟩`. A single shift by two months can differ from two shifts by one month. To schedule a series anchored on the 31st, compute each offset from the same starting date.

`std.time.FromUnixMilliseconds n` multiplies a signed exact integer by one million to produce an instant. `std.time.UnixMilliseconds t` floors the nanosecond count divided by one million. A nanosecond before the epoch belongs to millisecond `¯1`. Neither operation reads a clock.

```hapanta
"Billing on the last available day" ⊨
    ⟨parsed: first⟩ ↞ std.calendar.ParseDate "2024-01-31"
    ⟨date: second⟩ ↞ first std.calendar.AddMonths 1
    ⟨date: third⟩ ↞ first std.calendar.AddMonths 2
    (std.calendar.FormatDate second) ≡ ⟨formatted: "2024-02-29"⟩
    (std.calendar.FormatDate third) ≡ ⟨formatted: "2024-03-31"⟩
    (second std.calendar.DaysBetween third) ≡ ⟨days: 31⟩
```

### Calendar offsets and ambiguous times

The [calendar module](../../../library/packages/time/civil/calendar.hap) uses Gregorian dates in years 1 through 9999. `instant std.calendar.AtOffset seconds` converts one instant using a fixed offset. For changing offsets, `InZone` maps an instant to a local reading, while `Resolve` finds the instants that would display the requested reading. A missing hour has no such instant. A repeated hour can have two.

Pass a zone name, a record with `name` and `version`, or a frozen record that also has `at` and `offsets`. A frozen table supplies strictly increasing transition instants in Unix nanoseconds. It has one more offset than transitions. Offsets are in seconds and have magnitude below 86400. The first offset applies before the first transition. At the instant of a transition the next offset applies. A frozen table makes tests independent of the installed zone data.

Named lookups search the [offline IANA data](../../../library/packages/time/civil/tzdb.hap) by exact, case-sensitive name. A nonempty version must match the installed release. From 2100 the [lookup](../../../library/packages/time/civil/transitions.hap) repeats the next 400 Gregorian years. No host clock or timezone configuration is consulted. See [refreshing offline data](../../publishing.md#refresh-offline-data).

```hapanta
"A local reading can be skipped or repeated" ⊨
    date ← ⟨year: 1970, month: 1, day: 1⟩
    wall ← ⟨date: date, hour: 0, minute: 30, second: 0, nanosecond: 0⟩
    forward ← ⟨name: "Lab", version: "1", at: [0], offsets: 0‿3600⟩
    back ← {3600‿0}⌾_.offsets forward
    ⟨gap: missed⟩ ↞ wall std.calendar.Resolve forward
    missed.zone ≡ "Lab"
    ⟨ambiguous: choices⟩ ↞ wall std.calendar.Resolve back
    choices.unixNanoseconds ≡ ¯1800000000000‿1800000000000
    ⟨zoned: reading⟩ ↞ choices[1] std.calendar.InZone back
    reading.local ≡ wall
    reading.offset ≡ 0
```

`Resolve` also returns `unique` for a single instant. An invalid date, an unknown zone and an incompatible requested version have separate replies. A caller that schedules an event should record how it resolves ambiguity. The [calendar tests](../../../library/tests/cases/time/calendar.hap) compare a supplied table with installed rules.

## Reproducible experiments

[Version 1 of the random module](../../../library/packages/math/random/random.hap) is a pure state transition. `Seed` takes `⟨version: 1, seed: s⟩` with `1 ≤ s < 2147483647`. Each step multiplies the state by 48271 and takes the residue modulo 2147483647. The first draw uses the first updated state. `Take` accepts a nonnegative exact count up to the state's remaining budget, returning `values` and `next`. Reusing the earlier state reproduces the earlier sample.

```hapanta
"Reading a stream in chunks preserves its prefix" ⊨
    initial ← std.math.random.Seed ⟨version: 1, seed: 1⟩
    all ← initial std.math.random.Take 3
    all.values ≡ 48271‿182605794‿1291394886
    one ← initial std.math.random.Take 1
    rest ← one.next std.math.random.Take 2
    all.values ≡ one.values , rest.values
    all.next ≡ rest.next
    section ← initial std.math.random.Split 1
    section.remaining ≡ 65536
    (section std.math.random.Take 0).next ≡ section
```

`Split` selects a block of 65,536 draws by a nonnegative integer label. Label zero starts at the supplied state, label one skips one block, and so on. The source must have enough budget for the requested block. Derive streams from stable work labels to make results independent of worker assignment. These streams are for simulation and testing. [Entropy](services.md#security-and-transport) requires a capability.


`state std.math.random.Reservoir k` keeps up to `k` observations with `0 ≤ k < 2147483647`. Pass the returned reservoir to `reservoir std.math.random.Feed items` for each vector of the same element type. An empty chunk leaves the state intact. Zero capacity only increments `seen`. For nonzero capacity, keep the total below 2147483647. Invalid counts, changed types and a spent draw budget report `invalid`, `invalidType` and `exhausted` respectively.

The first `k` observations fill the reservoir without a draw. At prefix length `i > k`, an unbiased index below `k` replaces that slot. Under uniform draws a new observation enters with probability `k/i`. Each older observation remains with probability `(k/(i−1)) × (1−1/i) = k/i`. The state carries the prefix length and generator across chunk boundaries. See the [chunking cases](../../../library/tests/cases/math/reservoir.hap) and the [independent scalar simulation](../../../compiler/tests/app/scientific_test.go).

## Byte digests

Pass one of `sha256`, `sha384`, `sha512`, `sha3-224`, `sha3-256`, `sha3-384`, `sha3-512`, `blake2s`, `blake2b`, `blake3`, `crc32`, `crc32c`, `crc64`, `adler32`, `xxh32` or `xxh64` to `std.bytes.hash.Start`. An unknown spelling gives `invalid`. Feed positional byte vectors to the returned state. `Finish` returns bytes without consuming the state. The one-shot `algorithm std.bytes.hash.Sum bytes` wraps them in `digest`.

The BLAKE algorithms are unkeyed. BLAKE2s and BLAKE3 return 32 bytes and BLAKE2b returns 64. Each SHA variant returns its named bit length. CRC uses reflected IEEE, Castagnoli or CRC-64/XZ parameters. XXH32 and XXH64 use seed zero. Checksums use network byte order. Incremental state retains at most one final block plus the BLAKE3 chaining stack. Use a MAC when the application must authenticate data.

## Proportional text

[Text layout](../guides/formats/publishing.md#lay-out-text-and-pages) takes boxed runs of text, integer scalar advances and a height. The measured value includes cumulative positions and run boundaries. Breaks and clipping respect extended grapheme boundaries. Font selection, loading and shaping are caller responsibilities.

## Resolving portable references

`base std.io.path.Resolve reference` normalizes a decoded reference against a validated directory or the grant root `⟨⟩`. The result is `relative`, `invalid` or `outside`. The last two report a scalar offset in the reference. See the [resolution rules](../guides/system/operations.md#resolve-references-and-replace-a-group-of-files).
