# Browse stock totals in a desktop window

[Guides](README.md) · [Desktop programs](../library/catalog/interfaces.md#desktop-programs)

A stockroom keeps a line for every delivery or return. A colleague wants one total per item and a way to narrow the list while looking for a part. This example reads a small CSV file once, calculates the totals and keeps the grouped rows in the window model.

Create a directory called `data` alongside your program. Save these lines as `data/stock.csv` in UTF-8.

```csv
units,item
8,Bolt
12,Washer
3,Bracket
-2,Bolt
```

Save this program as `stock.hap`. It uses trial operations from the standard library. The decoder uses the column names, so the order of the fields in `line` can differ from the header.

```hapanta
line ← ⟨item: text, units: ℤ⟩
Total rows ← +/ rows.units
Totals bytes ←
    ⟨records: rows⟩ ↞ line std.formats.csv.Decode bytes
    sums ← std.data.table.Summarize ⟨rows: rows, key: _.item, reduce: Total⟩
    ⟨stock: std.data.table.OrderBy ⟨rows: sums, key: _.key⟩⟩

Load page ← ⟨load: page⟩
Search word ← ⟨search: word⟩
Visible m ←
    (m.prefix ≡ "") ∨ 0 = ≢ m.stock : m.stock
    Match name ← m.prefix std.text.StartsWith name
    m.stock[Match¨ m.stock.key]

Draw m ←
    rows ← Visible m
    page ← ⟨start: m.start, size: 2, total: ≢ rows, generation: m.prefix⟩
    count ← page.size ⌊ page.total - page.start
    shown ← count ↑ page.start ↓ rows
    filter ← std.ui.TextField ⟨key: "q", label: "Item prefix", value: m.prefix, change: Search⟩
    columns ← ⟨heading: "Item", value: _.key⟩‿⟨heading: "Units", value: _.value⟩
    table ← std.ui.Table ⟨id: "items", title: "Stock", rows: shown, key: _.key, columns: columns⟩
    nav ← std.ui.Pager ⟨key: "stock", page: page, request: Load⟩
    std.ui.Column filter‿table‿nav

m Step ⟨search: word⟩ ← m ∪ ⟨prefix: word, start: 0⟩
m Step ⟨load: page⟩ ←
    page.generation ≢ m.prefix : m
    m ∪ ⟨start: page.start⟩
⎕ m Update event ← m Step event
Dashboard rows ←
    model ← ⟨stock: rows, prefix: "", start: 0⟩
    ⟨title: "Stock totals", initial: model, draw: Draw, update: Update⟩

⎕ Browse session ←
    Send ← session.send
    first ← ⎕ Send ⟨key: "items", row: 0⟩
    _ ← ⎕ Send ⟨key: "stock.next", press: ⟨⟩⟩
    last ← ⎕ Send ⟨key: "items", row: 0⟩
    _ ← ⎕ Send ⟨key: "q", change: "Br"⟩
    match ← ⎕ Send ⟨key: "items", row: 0⟩
    empty ← ⎕ Send ⟨key: "q", change: "X"⟩
    nodes ← empty.windows[0].nodes
    ⟨first: first.cells, last: last.cells, match: match.cells, range: nodes.label[nodes.key = "stock.status"]⟩

"A search from the last page returns to the first match" ⊨
    ⟨stock: rows⟩ ↞ Totals b"units,item\n8,Bolt\n12,Washer\n3,Bracket\n-2,Bolt\n"
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: Dashboard rows, run: Browse⟩
    session.reply.first ≡ "Bolt"‿"6"
    session.reply.last ≡ "Washer"‿"12"
    session.reply.match ≡ "Bracket"‿"3"
    session.reply.range ≡ ["0 / 0"]

⎕ Main env ⇐
    input ← ⎕ env.files std.io.fs.ReadBytes ⟨path: "stock.csv", limit: 65536⟩
    ¬ ("bytes" ⍙ input).exists : ⟨status: 2, diagnostic: "Cannot read stock.csv within 64 KiB"⟩
    result ← Totals input.bytes
    ¬ ("stock" ⍙ result).exists : ⟨status: 2, diagnostic: "Check the stock header and rows"⟩
    ⎕ env.window std.ui.Run Dashboard result.stock
```

Run the test from the directory containing `stock.hap`. It needs no file or window grant. Then launch the application with read access to the data directory and a window.

```powershell
hapanta test stock.hap
hapanta run stock.hap --grant files=read:data --grant window
```

## Try it

1. The first page shows **Bolt** with 6 units and **Bracket** with 3. Choose **Next** to see **Washer** with 12. The range changes from `1–2 / 3` to `3–3 / 3`.
2. Enter `Br` in **Item prefix**. The first page now shows only **Bracket**. Try `X` for an empty table, then clear the field. Matching is literal and case sensitive.
3. Close the window. Change `-2` to `two` and run the program again. The program reports a bad CSV file before opening a window. A header with no rows is valid.

`Draw` builds a small table for the current page. The prefix also identifies the result set, so a late page request for a different prefix cannot change the position. The whole input must fit in memory. For larger sources, let a [paged table](../../library/tests/cases/ui/paging.hap) request rows as they come into view. See the [desktop starter](../../tools/starters/templates/desktop/README.md) for a project with a launch profile.
