# Turn a query and a JSON feed into a team report

[Guides](README.md) · [Querying JSON](../library/guides/formats/interchange.md#query-a-document)

A team lead wants total points for a list of teams. The request names the teams in display order and sets a minimum score per ticket. The feed can have extra fields and the teams may have no matching tickets. A team with zero qualifying tickets must still appear.

This example uses trial operations. Save the single block as `report.hap`. Only `Main` uses the console. The same `Report` verb can take a query string and response bytes from a service.

```hapanta
query ← ⟨team: text[team:·], minimum: ℤ⟩
ticket ← ⟨team: text, points: ℤ⟩
limits ← ⟨bytes: 65536, depth: 8, items: 4096, digits: 12⟩
Names request ← ∧/ request.team ≠ ""
rules ← [
    ("team" std.web.form.Length ⟨minimum: 1, maximum: 32, unit: "items"⟩) ⋄
    (std.web.form.Rule ⟨field: "team", code: "blank", test: Names⟩) ⋄
    ("minimum" std.web.form.Range ⟨low: 0, high: 100⟩)
]

Team name ← ⟨team: name⟩
Total group ← ⟨team: group.left.team, points: +/ group.right.points⟩
raw Report bytes ←
    ⟨pairs: pairs⟩ ↞ std.uri.ParseQuery raw
    ⟨valid: fields⟩ ↞ query std.web.form.Bind pairs
    ⟨valid: request⟩ ↞ rules std.web.form.Check fields
    input ← ⟨bytes: bytes, limits: limits⟩
    ⟨decoded: tickets⟩ ↞ ticket[ticket:·] std.formats.json.ProjectWithin input
    selected ← tickets[tickets.points ≥ request.minimum]
    teams ← std.data.table.DistinctBy ⟨rows: Team¨ request.team, key: _.team⟩
    groups ← std.data.table.GroupJoin ⟨rows: teams, key: _.team, lookup: selected, by: _.team⟩
    ⟨report: Total¨ groups⟩

"Empty input keeps each requested team once" ⊨
    ⟨report: rows⟩ ↞ "team=a&team=b&team=a&minimum=0" Report b"[]"
    rows.team ≡ ("a"‿"b")@[team]
    rows.points ≡ (0‿0)@[team]

"Reject ambiguous requests before processing the feed" ⊨
    result ← "team=a&minimum=1&minimum=2" Report b"broken"
    result ≡ ⟨invalid: [⟨field: "minimum", code: "duplicate"⟩]⟩

⎕ Main _ ⇐
    args ← ⎕ std.app.process.Arguments ⟨⟩
    1 ≠ ≢ args : ⟨status: 2, diagnostic: "Supply one query string"⟩
    line ← ⎕ std.io.console.ReadLine ⟨⟩
    result ← args[0] Report std.text.Utf8 line
    ("invalid" ⍙ result).exists : ⟨status: 2, diagnostic: "Check the query fields"⟩
    ¬ ("report" ⍙ result).exists : ⟨status: 2, diagnostic: "Check the ticket feed"⟩
    ⟨decoded: json⟩ ↞ std.text.FromUtf8 std.formats.json.Encode result.report
    _ ← ⎕ std.io.console.Print json
    0
```

Run the tests and pipe one line of JSON to the application. In PowerShell, single quotes protect the ampersands and the double quotes inside the JSON.

```powershell
hapanta test report.hap
$feed = '[{"team":"red","points":4,"title":"Fix build"},{"team":"blue","points":1},{"team":"red","points":3}]'
$feed | hapanta run report.hap -- 'team=blue&team=red&minimum=2'
```

Blue comes first because the request lists it first. Its one ticket falls below the threshold. Both red tickets count.

```json
[{"points":0,"team":"blue"},{"points":7,"team":"red"}]
```

## What to change

* Set `minimum=1`. Blue now has one point. Add `&team=green` to keep a team missing from the feed.
* Add `&minimum=3`. Repeated scalar parameters fail before JSON decoding. Removing all teams or supplying `team=` also fails. On failure the CLI writes a short diagnostic to standard error, exits with status 2 and prints no partial report.
* Replace `ProjectWithin` with `DecodeWithin`. The extra `title` field now causes a decoding error. Projection still checks that every skipped value is well-formed and within the [JSON limits](../library/catalog/formats.md).
* Switch to [`std.data.table.Summarize`](../library/catalog/arrays.md) when only teams present in the filtered rows should appear. Here the left side of `GroupJoin` defines the result order. It retains the `team` axis, and the right side of each group retains the `ticket` axis. The sum of an empty integer column is zero.

In a service, bound the query and body at the transport before reading either into memory. The JSON byte limit applies to an already supplied buffer. The console example reads a single line first. Keep request errors separate from upstream feed errors and translate [field codes](../library/catalog/application.md#bind-request-fields) locally. The UI can use [the same field issues](../library/catalog/interfaces.md#editing-and-feedback).
