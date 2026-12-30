# Text processing

[Library](../../README.md) · [Guides](../README.md) · [std.text](../../modules.md#text) · [Text packages](../../packages.md#text)

Use `std.text` for literal splits, pattern matching and display width. The examples below work on text in memory.

[Text packages](../../../../library/packages/text) · [Encodings](../formats/encodings.md)

[Text contracts](../../catalog/values.md) <!-- checkout -->

## Split a field and display a label

Use `std.text.Cut` for one literal split. It returns `cut` with `before` and `after`, or `absent`. `SplitN` accepts a nonempty delimiter and a nonnegative maximum field count. Zero returns no fields. One keeps the whole input. Larger limits preserve empty fields and leave the remainder intact.

```hapanta
"Keep the rest of the label intact" ⊨
    line ← "name:Zoë:team"
    "Zoë:team" ≡ (":" std.text.Cut line).cut.after
    "name=Zoë:team" ≡ std.text.Replace ⟨in: line, find: ":", with: "=", limit: 1⟩
    "name"‿"Zoë:team" ≡ ⟨delimiter: ":", limit: 2⟩ std.text.SplitN line
    "Zoë" ≡ ":team" std.text.RemoveSuffix "name:" std.text.RemovePrefix line
    "  Zoë" ≡ 5 std.text.PadLeft "Zoë"
    "━━━" ≡ 3 std.text.Repeat "━"
```

`RemovePrefix` and `RemoveSuffix` strip one exact occurrence. `Repeat`, `PadLeft` and `PadRight` require a nonnegative integer on the left. Padding counts extended grapheme clusters, adds spaces and preserves longer strings.

`Upper` and `Lower` apply the full default Unicode mappings, including expansions and contextual Greek sigma. `Title` titlecases the first cased character of each word segment and lowercases later characters. Use `FoldCase` for caseless matching. Apply `Normalize` explicitly when canonical equivalence matters.

## Boundaries and terminal cells

`std.text.segment.Words` and `Sentences` return every segment from the [Unicode default boundary rules](https://www.unicode.org/reports/tr29/tr29-49.html). Concatenate the result to recover the input. `std.text.Words` remains the whitespace tokenizer. These functions use no dictionary or abbreviation list.

```hapanta
"Count cells independently of UTF-8 bytes" ⊨
    "Can't"‿" "‿"wait"‿"!" ≡ std.text.segment.Words "Can't wait!"
    "Hi!  "‿"Bye." ≡ std.text.segment.Sentences "Hi!  Bye."
    5 = std.text.width.Measure "é雪👩‍🔬"
    "雪"‿"ab" ≡ (2 std.text.width.Wrap "雪 ab").lines
```

`Measure` counts a wide, fullwidth or emoji presentation cluster as two cells. Ambiguous widths count as one. A cluster of only combining marks, formatting characters or controls contributes zero. Tab stops, terminal escape sequences and font-specific shaping require application policy. `Wrap` takes a positive cell limit, prefers spaces and tabs, preserves hard breaks and keeps an oversize grapheme intact on its own line. Nonpositive limits return `invalid`.

## Compile a regular expression

Keep the `compiled` result for subsequent calls. `Match` requires the entire subject. `Search` selects the leftmost viable match. Both return `match`, `absent` or `limit`. Offsets count scalars from zero and exclude the end. Entry zero in `groups` covers the whole match. An unmatched capture has `matched: false` and offsets of ¯1. A participating empty capture has equal nonnegative offsets.

```hapanta
"Reuse a pattern for extraction and replacement" ⊨
    p ← (std.text.regex.Compile "(\\p{L}+)-(\\d+)").compiled
    found ← (p std.text.regex.Search "📦雪-27").match
    1 = found.start
    "27" ≡ found.groups[2].value
    "27:雪" ≡ (p std.text.regex.Replace ⟨in: "雪-27", with: "$2:$1"⟩).replaced
    sep ← (std.text.regex.Compile "[,;]+").compiled
    "a"‿"b"‿"" ≡ (sep std.text.regex.Split "a;,b;").fields
```

The general dialect supports alternation, capturing and `(?:...)` groups, ranges, negated classes, Unicode general categories, ASCII `\d`, `\w`, `\s` and their complements, anchors, greedy quantifiers and lazy suffixes. Dot excludes CR and LF. Backreferences, inline flags, lookaround and named groups are outside this dialect. JSONPath retains its separate [I-Regexp semantics](../formats/interchange.md).

`Compile` returns `invalid` on bad syntax, over 512 scalars, nesting beyond 32 or explicit counts longer than six digits. Open repetitions have a ceiling of one million. Execution uses an ordered alternative stack with at most 4,096 pending states and a 200,000-step budget per operation. Exhaustion returns `limit`. Replacements accept `$0`, numbered groups and `$$`. Invalid references return `invalid` even with no matches. Split and replacement advance after empty hits and skip an empty match immediately following a nonempty one.

## Compare names

```hapanta
"Choose a distance or a locale-specific order" ⊨
    3 = "kitten" std.text.distance.Levenshtein "sitting"
    2 = "CA" std.text.distance.DamerauLevenshtein "ABC"
    173r180 = "MARTHA" std.text.distance.JaroWinkler "MARHTA"
    "z"‿"å"‿"ä"‿"ö" ≡ ("sv-SE" std.text.collation.Sort "ö"‿"ä"‿"å"‿"z").sorted
    0 = (std.text.collation.Compare ⟨locale: "de", left: "é", right: "é"⟩).order
    "Privet" ≡ std.text.transliterate.Latin "Привет"
```

Distance operations compare scalars as supplied. Levenshtein keeps one prior row. Unrestricted Damerau–Levenshtein supports overlapping edits and retains the matrix. Jaro–Winkler returns an exact similarity from zero to one with a prefix bonus above 0.7.

Collation supports `en`, `de`, `fr`, `es` and `sv`. It grades folded base letters, combining accents in U+0300 through U+036F and normalized spelling, with Spanish ñ and Swedish å, ä, ö tailoring. Sorting preserves canonical ties. This limited ordering does not implement the complete Unicode Collation Algorithm.

`std.text.transliterate.Latin` applies a simple Greek and Cyrillic letter table. It preserves unrelated characters. Use `rules std.text.transliterate.Map word` for a vector of `from` and `to` records in any scripts. The longest key wins. Empty or duplicate keys return `invalid`. The output is in `mapped`.

## Display localized values

```hapanta
"Format a price, count and civil date" ⊨
    "1.234,50" ≡ (std.text.locale.Number ⟨locale: "de", value: 2469r2, places: 2⟩).formatted
    "$12.50" ≡ (std.text.locale.Currency ⟨locale: "en-US", currency: "USD", value: 25r2⟩).formatted
    "few" ≡ ("pl" std.text.locale.Plural 22).category
    date ← ⟨year: 2024, month: 2, day: 29⟩
    "29/02/2024" ≡ (std.text.locale.Date ⟨locale: "en-GB", date: date⟩).formatted
```

Pass a language tag explicitly. Profiles cover `en`, `de`, `es`, `fr`, `hi`, `ja`, `pl`, `ru` and `sv`. The primary language selects the profile. US English uses month first, and Indian English shares Hindi grouping. Unsupported profiles and currencies return `unsupported`. These profiles use Latin digits, a fixed short Gregorian date, and cardinal categories for numeric values without visible trailing zeros. Region-specific patterns and plural rules outside these profiles require separate data.

Use exact integers or rationals. Number formatting supports 0 through 2,048 decimal places, rounds ties to even and limits the scaled magnitude to 4,096 digits. Currency selects the minor precision for USD, EUR, GBP, JPY, INR, SEK, PLN, RUB, CHF, CAD, KRW and KWD.

## Render a conditional list

```hapanta
"Escape untrusted values exactly once" ⊨
    pattern ← "{{#if show}}{{#each rows}}<li>{{name}}</li>{{/each}}{{else}}empty{{/if}}"
    fields ← ⟨show: true, rows: [⟨name: "A&B"⟩]⟩
    "<li>A&amp;B</li>" ≡ (std.text.template.Render ⟨pattern: pattern, fields: fields⟩).formatted
```

Keep the template trusted. Insertions escape HTML text metacharacters. JavaScript, CSS and URL contexts need their own encoding. Conditions require booleans. Each iteration looks up fields in its current record. Inactive sections validate syntax without requiring values. A missing value yields `missing`, malformed input yields `invalid` and excessive nesting or work yields `limit`. The renderer permits 1,024 tags, 32 nested blocks and a budget of 65,536 evaluation steps. Use `std.text.format.Template` for the existing flat literal-slot format.

## Reference data

The [Unicode source package](../../../../library/packages/text/unicode) pins [Unicode 18.0.0](https://www.unicode.org/Public/18.0.0/ucd/) under the [Unicode license](../../../../library/packages/text/unicode/UNICODE-LICENSE.txt). Case tables use UnicodeData, unconditional SpecialCasing and the Cased and Case_Ignorable properties. Word and sentence intervals use the two auxiliary break property files with Extended_Pictographic for words. Cell intervals combine EastAsianWidth, UnicodeData and emoji-data. Range ends are inclusive. Sparse mapping keys have a sentinel above the highest scalar and offsets into the expansion vectors.

The conformance checks compare all five source columns in the normalization data against all four forms. They repeat the same checks in groups of 32 rows separated by line feeds, which prevent composition across rows. The [bidirectional checks](../../../../compiler/tests/app/bidi_test.go) compare resolved levels and visual order for the supported implicit-direction subset. <!-- checkout -->

[Hapanta cases](../../../../library/tests/cases/text/processing.hap) · [Integration checks](../../../../compiler/tests/app/text_processing_test.go) · [Unicode data tests](../../../../compiler/tests/app/unicode_test.go) <!-- checkout -->
