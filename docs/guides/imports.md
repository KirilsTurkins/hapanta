# Total a CSV file in batches

[Guides](README.md) · [CSV records and fragments](../library/guides/formats/interchange.md#csv-records-and-fragments)

A supplier sends a file of deliveries. The quantity in each row must fit an unsigned 32-bit integer, but a full week can exceed that range. The importer should report the first bad record and print a total only when the file is complete.

Create a `data` directory and save these lines as `data/deliveries.csv` in UTF-8. Leave the line break in the last quoted name. A physical line need not be a record.

```csv
item,units
Bolt,8
"Nut, brass",12
"Bracket
large",3
```

Save the program as `deliveries.hap`. It uses trial operations from the standard library. The read grant covers the data directory. The parser limits are in bytes and include the header in the record count.

```hapanta
delivery ← ⟨item: text, units: u32⟩
limits ← ⟨bytes: 67108864, record: 32768, field: 24576, rows: 100001, columns: 2⟩

Check batch ←
    bad ← "invalid" ⍙ batch
    Message issue ←
        row ← std.text.Show 1 + issue.row
        offset ← std.text.Show issue.position
        "Invalid " , issue.field , " in data row " , row , " at byte " , offset
    bad.exists : ⟨error: Message bad.value⟩
    ("badHeader" ⍙ batch).exists : ⟨error: "Expected item and units columns"⟩
    ("malformed" ⍙ batch).exists : ⟨error: ("Malformed CSV at byte " , std.text.Show batch.malformed)⟩
    ("limit" ⍙ batch).exists : ⟨error: "CSV limit exceeded"⟩
    ⟨added: +/ ⊥ batch.records.units⟩

Accumulate ⟨state: s, item: bytes⟩ ←
    batch ← s.parser std.formats.csv.Feed bytes
    result ← Check batch
    ("error" ⍙ result).exists : ⟨stop: result⟩
    ⟨continue: ⟨total: s.total + result.added, parser: batch.state⟩⟩

⎕ Total source ←
    start ← ⟨total: 0, parser: delivery std.formats.csv.StartRecords limits⟩
    ⟨finished: s⟩ ↞ ⎕ source std.task.stream.FoldUntil ⟨initial: start, step: Accumulate⟩
    ⟨added: n⟩ ↞ Check std.formats.csv.Finish s.parser
    ⟨total: s.total + n⟩

⎕ Example parts ←
    source ← (std.task.stream.From parts) std.task.stream.Map ⟨apply: std.text.Utf8⟩
    ⎕ Total source

"A split header and a final row without a newline still count" ⊨
    result ← ⎕ Example "units,it"‿"em\n4294967295,Bolt\n1,Nut"
    result ≡ ⟨total: 4294967296⟩

"An invalid last row returns only its location" ⊨
    result ← ⎕ Example "item,units\nBolt,8\n"‿"Nut,-1"
    result ≡ ⟨error: "Invalid units in data row 2 at byte 18"⟩

⎕ Main env ⇐
    ⟨relative: file⟩ ↞ std.io.path.Relative "deliveries.csv"
    result ← ⎕ env.files std.io.fs.WithRead ⟨path: file, run: Total⟩
    ("error" ⍙ result).exists : ⟨status: 2, diagnostic: result.error⟩
    ¬ ("total" ⍙ result).exists : ⟨status: 2, diagnostic: "Cannot read deliveries.csv"⟩
    _ ← ⎕ std.io.console.Print result.total
    0
```

```powershell
hapanta test deliveries.hap
hapanta run deliveries.hap --grant files=read:data
```

The sample prints `23`. Change `12` to `-1` and run again. The diagnostic names data row 2 and its starting byte. Row numbers in this message start at one. Byte offsets start at zero and count both bytes of a CRLF line ending.

## What stays in memory

`WithRead` lends the callback a source of byte chunks. `FoldUntil` keeps the exact running total and a parser cursor. The cursor holds the accepted header, parser counters and the unfinished record. Each step releases the completed batch once its quantities have been added. The field and record limits bound the size of incomplete input. Widening the quantities before addition lets their total exceed the per-row limit.

`Feed` can return good records alongside a later error. This importer discards the total on any failure. A program that commits each batch needs its own recovery policy. The [ledger benchmark](../../tools/benchmarker/suites/macro/database/README.md) shows how a batch can roll back and replay. For a file small enough to load at once, try the [desktop dashboard](dashboard.md).
