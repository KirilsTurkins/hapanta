package app

import (
	"fmt"
	"strings"
	"testing"
)

// Exercise both the public constructors and the boundary that accepts
// arbitrary boxed view records from application code.
func TestUIFramework(t *testing.T) {
	i := installed(t)
	input := i.write(t, `Entry i ← ⟨key: ("item" , std.text.Show i), label: "Team", pinned: i = 1⟩
allRows ← Entry¨ ⍳ 64
day ← ⟨year: 2024, month: 2, day: 29⟩
period ← ⟨start: day, end: day⟩
initial ← ⟨amount: 0, night: false, roster: ⟨⟩, when: period, shown: true‿true, nav: true, page: "team", members: ["x"], find: "", deck: ⟨rows: allRows⟩⟩
items ← ⟨key: "x", label: "One"⟩‿⟨key: "x", label: "Two"⟩
Change x ← ⟨amount: x⟩

mode Make m ←
    title ← std.ui.Heading ⟨text: "A & B", level: 1⟩
    mode ≡ "accent" : std.ui.Theme ⟨child: title, accent: "#eeeeee;background:red"⟩
    mode ≡ "rgb" : std.ui.Theme ⟨child: title, colors: ⟨surface: "#cc0g11"⟩⟩
    mode ≡ "preset" : std.ui.Theme ⟨child: title, preset: "springs"⟩
    mode ≡ "palette" : std.ui.Theme ⟨child: title, colors: ⟨linkColor: "#334455"⟩⟩
    mode ≡ "symbol" : std.ui.Icon ⟨name: "not-an-icon", alt: "Home"⟩
    mode ≡ "icon" : std.ui.Icon ⟨name: "check", size: 11⟩
    mode ≡ "both" : std.ui.Icon ⟨name: "home", pixels: []⟩
    mode ≡ "strokes" : ⊂ ⟨kind: "icon", properties: ⟨alt: "Unsafe", strokes: 1‿4 ⍴ 0‿0‿25‿1, size: 12⟩⟩
    mode ≡ "mode" : std.ui.Theme ⟨child: title, mode: "invisible"⟩
    mode ≡ "font" : std.ui.Theme ⟨child: title, family: "random"⟩
    mode ≡ "fontSize" : std.ui.Style ⟨child: title, fontSize: 25⟩
    mode ≡ "density" : std.ui.Style ⟨child: title, density: "tiny"⟩
    mode ≡ "page" : std.ui.Shell ⟨key: "nav", selected: "q", items: [⟨key: "x", label: "Only"⟩], child: title⟩
    mode ≡ "rail" : std.ui.Shell ⟨key: "nav", selected: "x", items: items, child: title⟩
    areas ← ⟨key: "team", label: "Team"⟩‿⟨key: "notes", label: "Notes"⟩
    optionsMenu ← m std.ui.Bind ⟨key: "nav", accelerator: "Ctrl+B"⟩
    people ← ⟨key: "x", label: "Ana"⟩‿⟨key: "y", label: "Luca"⟩‿⟨key: "z", label: "Luna"⟩
    picker ← m std.ui.Bind ⟨key: "members", label: "Members", items: people, query: m std.ui.Bind ⟨key: "find"⟩, bulk: true⟩
    shell ← m std.ui.Bind ⟨key: "page", items: areas, placement: "top", navigation: optionsMenu, child: title⟩
    list ← m std.ui.Bind ⟨key: "deck", label: "Teams", shortcuts: ⟨up: "Alt+U"⟩⟩
    mode ≡ "deck" : std.ui.ReorderList list
    mode ≡ "duplicateOrder" : std.ui.ReorderList list ∪ ⟨value: ⟨rows: items⟩⟩
    mode ≡ "orderEmpty" : std.ui.ReorderList list ∪ ⟨value: ⟨rows: 0 ↑ allRows⟩⟩
    mode ≡ "orderLimit" : std.ui.ReorderList list ∪ ⟨value: ⟨rows: Entry¨ ⍳ 65⟩⟩
    mode ≡ "orderUnknown" : std.ui.ReorderList list ∪ ⟨value: ⟨rows: allRows, current: "abc"⟩⟩
    mode ≡ "orderLabel" : std.ui.ReorderList list ∪ ⟨value: ⟨rows: [⟨label: "  ", key: "x"⟩]⟩⟩
    mode ≡ "metricTrend" : std.ui.Metric ⟨label: "Music", value: 3, trend: ⟨values: 2‿3⟩⟩
    mode ≡ "navigation" : std.ui.Shell shell ∪ ⟨child: std.ui.CheckList picker⟩
    mode ≡ "position" : std.ui.Shell shell ∪ ⟨placement: "over"⟩
    mode ≡ "navKey" : std.ui.Shell shell ∪ ⟨navigation: (optionsMenu ∪ ⟨key: "page.to.team"⟩)⟩
    mode ≡ "navFlag" : std.ui.Shell shell ∪ ⟨navigation: (optionsMenu ∪ ⟨value: "yes"⟩)⟩
    mode ≡ "queryKey" : std.ui.CheckList picker ∪ ⟨query: (picker.query ∪ ⟨key: "members_x"⟩)⟩
    mode ≡ "query" : std.ui.CheckList picker ∪ ⟨query: ⟨value: ""⟩⟩
    mode ≡ "columns" : std.ui.CheckList picker ∪ ⟨columns: 13⟩
    mode ≡ "minimumChoice" : std.ui.CheckList picker ∪ ⟨min: 2⟩
    mode ≡ "maximumChoice" : std.ui.CheckList picker ∪ ⟨max: 4⟩
    mode ≡ "route" : std.ui.Shell ⟨key: "nav", selected: "x", items: [⟨key: "x", label: "Only"⟩], child: title⟩
    mode ≡ "dialog" : std.ui.Dialog ⟨width: 159⟩
    mode ≡ "focus" : std.ui.Dialog ⟨key: "q", title: "Test", initialFocus: "no",
        child: std.ui.Button ⟨key: "ok", label: "Close", event: ⟨⟩⟩⟩
    field ← ⟨key: "find", label: "Name", required: true, length: 1‿1⟩
    mode ≡ "inline" : m std.ui.Form ⟨fields: [field], submit: ⟨key: "save", label: "Save", event: ⟨night: true⟩⟩⟩
    mode ≡ "fieldCount" : m std.ui.Form ⟨fields: [field ∪ ⟨length: [1]⟩]⟩
    mode ≡ "fieldRange" : m std.ui.Form ⟨fields: [field ∪ ⟨length: 2‿1⟩]⟩
    mode ≡ "fieldNegative" : m std.ui.Form ⟨fields: [field ∪ ⟨length: ¯1‿2⟩]⟩
    mode ≡ "fieldText" : m std.ui.Form ⟨fields: [field ∪ ⟨key: "night"⟩]⟩
    mode ≡ "fieldRequired" : m std.ui.Form ⟨fields: [⟨key: "amount", label: "N", required: true⟩]⟩
    mode ≡ "emptyForm" : m std.ui.Form ⟨fields: []⟩
    mode ≡ "repeated" : m std.ui.Form ⟨fields: items⟩
    mode ≡ "absent" : m std.ui.Form ⟨fields: [items[0]]⟩
    mode ≡ "rule" : m std.ui.Form ⟨fields: [⟨key: "night", label: "Night"⟩], rules: [std.web.form.Required "other"]⟩
    mode ≡ "orders" : std.ui.Collection ⟨key: "rows", orders: items, value: ⟨⟩⟩
    mode ≡ "shortWizard" : m std.ui.Wizard ⟨key: "amount", steps: []⟩
    mode ≡ "wizardStep" : (m ∪ ⟨amount: 2⟩) std.ui.Wizard ⟨key: "amount", steps: items⟩
    mode ≡ "stepContent" : m std.ui.Wizard ⟨key: "amount", steps: items⟩
    mode ≡ "nestedSubmit" : m std.ui.Wizard ⟨key: "amount", steps: ⟨title: "Step", fields: items, submit: ⟨⟩⟩‿⟨title: "Last", fields: items, submit: ⟨⟩⟩⟩
    mode ≡ "colorHex" : std.ui.ColorPicker ⟨key: "ink", value: "#123"⟩
    mode ≡ "colorNames" : std.ui.ColorPicker ⟨key: "ink", value: "#123456", labels: ["R"]⟩
    mode ≡ "colorRepeat" : std.ui.ColorPicker ⟨key: "ink", value: "#123456", change: Change,
        swatches: ⟨color: "#FFAA00", label: "One"⟩‿⟨color: "#ffaa00", label: "Two"⟩⟩
    mode ≡ "folded" : std.ui.Accordion ⟨key: "q", items: items⟩
    mode ≡ "expanded" : std.ui.Accordion ⟨key: "q", items: [items[0]], selected: "other"⟩
    mode ≡ "order" : std.ui.Collection ⟨key: "rows", orders: [items[0]], value: ⟨order: "other"⟩⟩
    mode ≡ "cut" : std.ui.Collection ⟨key: "rows", orders: [items[0]], value: ⟨start: 2⟩⟩
    mode ≡ "many" : std.ui.Collection ⟨key: "rows", size: 1001, value: ⟨⟩⟩
    mode ≡ "commands" : std.ui.CommandPalette ⟨key: "commands", commands: items, value: ⟨⟩⟩
    mode ≡ "limitCommands" : std.ui.CommandPalette ⟨key: "commands", commands: items, limit: 17⟩
    mode ≡ "cursor" : std.ui.CommandPalette ⟨key: "commands", commands: [], value: ⟨index: ¯1⟩⟩
    mode ≡ "radius" : std.ui.Theme ⟨child: title, radius: 33⟩
    mode ≡ "tiles" : std.ui.Tiles ⟨columns: 13, children: [title]⟩
    mode ≡ "grid" : std.ui.Tiles ⟨minimum: 47, children: [title]⟩
    mode ≡ "purpose" : std.ui.TextField ⟨key: "x", label: "Test", purpose: "file"⟩
    mode ≡ "fill" : std.ui.TextField ⟨key: "x", label: "Test", autocomplete: "untrusted"⟩
    mode ≡ "avatar" : std.ui.Avatar ⟨name: "   "⟩
    mode ≡ "area" : std.ui.TextArea ⟨rows: 1⟩
    mode ≡ "variant" : std.ui.Button ⟨variant: "hidden"⟩
    mode ≡ "step" : std.ui.Slider ⟨value: 0, step: 0⟩
    mode ≡ "limit" : std.ui.Slider ⟨value: 0, max: 1000001⟩
    mode ≡ "end" : std.ui.Slider ⟨value: 0, max: 101, step: 10⟩
    mode ≡ "choice" : std.ui.RadioGroup ⟨key: "radio", label: "Pick", change: Change, items: items⟩
    mode ≡ "check" : std.ui.CheckList ⟨key: "flags", label: "Steps", change: Change, items: items⟩
    calendar ← m std.ui.Bind ⟨key: "when", label: "Stay"⟩
    earlier ← day ∪ ⟨day: 28⟩
    mode ≡ "period" : std.ui.Calendar calendar
    mode ≡ "periodStart" : std.ui.Calendar calendar ∪ ⟨value: ⟨start: day⟩⟩
    mode ≡ "periodOrder" : std.ui.Calendar calendar ∪ ⟨value: period ∪ ⟨end: earlier⟩⟩
    mode ≡ "periodEndpoint" : std.ui.Calendar calendar ∪ ⟨value: period ∪ ⟨active: "middle"⟩⟩
    mode ≡ "periodInactive" : std.ui.Calendar calendar ∪ ⟨value: ⟨start: earlier, end: day, active: "end"⟩, min: day⟩
    mode ≡ "periodLabels" : std.ui.Calendar calendar ∪ ⟨rangeLabels: "From"‿"To"⟩
    mode ≡ "calendar" : std.ui.Calendar ⟨key: "date", value: day, min: ⟨year: 2025, month: 1, day: 1⟩⟩
    mode ≡ "leap" : std.ui.Calendar ⟨key: "date", value: ⟨year: 2023, month: 2, day: 29⟩⟩
    time ← ⟨key: "time", label: "Time", value: ⟨hour: 23, minute: 59⟩, change: {⍵}⟩
    choices ← ⟨key: "room", label: "Room", value: "", change: {⟨room: ⍵⟩}⟩
    mode ≡ "countStep" : std.ui.Counter ⟨value: 3, step: 2, change: {⍵}⟩
    mode ≡ "countOver" : std.ui.Counter ⟨value: 101, change: {⍵}⟩
    mode ≡ "countManual" : std.ui.Counter ⟨value: 1, step: 3, up: 1, down: ¯1⟩
    mode ≡ "countMixed" : std.ui.Counter ⟨value: 1, up: 1, down: ¯1, change: {⍵}⟩
    mode ≡ "rowCount" : std.ui.Row ⟨children: title‿title, weights: [1]⟩
    mode ≡ "rowZero" : std.ui.Row ⟨children: title‿title, weights: 1‿0⟩
    mode ≡ "rowLarge" : std.ui.Row ⟨children: title‿title, weights: 65‿10⟩
    mode ≡ "rowMinimum" : std.ui.Row ⟨children: title‿title, weights: 2‿1, minimum: 23⟩
    mode ≡ "rowForged" : ⊂ ⟨kind: "row", properties: ⟨children: title‿title, stops: 0‿1‿1, required: 100⟩⟩
    mode ≡ "suggestRepeat" : std.ui.TextField choices ∪ ⟨suggestions: "A"‿"A"⟩
    mode ≡ "suggestLines" : std.ui.TextField choices ∪ ⟨suggestions: ["one\ntwo"]⟩
    mode ≡ "suggestBlank" : std.ui.TextField choices ∪ ⟨suggestions: [""]⟩
    mode ≡ "suggestLong" : std.ui.TextField choices ∪ ⟨suggestions: ["" std.text.Join ({"a"}¨ ⍳ 257)]⟩
    mode ≡ "suggestMany" : std.ui.TextField choices ∪ ⟨suggestions: std.text.Show¨ ⍳ 257⟩
    mode ≡ "suggestPassword" : std.ui.TextField choices ∪ ⟨purpose: "password", suggestions: ["X"]⟩
    mode ≡ "suggestLocked" : std.ui.TextField choices ∪ ⟨readOnly: true, suggestions: ["A"]⟩
    mode ≡ "hour" : std.ui.TimePicker time ∪ ⟨value: ⟨hour: 24, minute: 0⟩⟩
    mode ≡ "minute" : std.ui.TimePicker time ∪ ⟨value: ⟨hour: 11, minute: ¯1⟩⟩
    mode ≡ "second" : std.ui.TimePicker time ∪ ⟨value: ⟨hour: 23, minute: 59, second: 60⟩⟩
    mode ≡ "clockZero" : std.ui.TimePicker time ∪ ⟨step: 0⟩
    mode ≡ "clockStep" : std.ui.TimePicker time ∪ ⟨step: 7⟩
    mode ≡ "clockOff" : std.ui.TimePicker time ∪ ⟨step: 5⟩
    mode ≡ "clockLabels" : std.ui.TimePicker time ∪ ⟨labels: ["hour"]⟩
    mode ≡ "historyZero" : std.ui.Text std.text.Show std.ui.history.Start ⟨value: 0, limit: 0⟩
    mode ≡ "historyLimit" : std.ui.Text std.text.Show std.ui.history.Start ⟨value: 0, limit: 1025⟩
    h ← std.ui.history.Start ⟨value: "now", limit: 1⟩
    mode ≡ "historyOverflow" : std.ui.Text (std.ui.history.Undo h ∪ ⟨before: [⊂ "a" ⋄ ⊂ "b"], canUndo: true⟩).value
    mode ≡ "historyStack" : std.ui.Text (std.ui.history.Undo h ∪ ⟨before: 1‿2⟩).value
    mode ≡ "historyFlags" : std.ui.Text (std.ui.history.Redo h ∪ ⟨canRedo: true⟩).value
    mode ≡ "identity" : std.ui.Table ⟨rows: [⟨word: "Hello"⟩]⟩
    rows ← ⟨id: 7, name: "Kim"⟩‿⟨id: 8, name: "Sam"⟩
    base ← ⟨key: "roster", size: 1, orders: [⟨key: "id", label: "Key", by: _.id⟩],
        search: _.name, rows: rows, selectionMode: "multiple", table: ⟨title: "Members"⟩⟩
    options ← m std.ui.Bind base
    seriesOne ← ⟨name: "North", x: 1‿2, y: 3‿4⟩
    seriesTwo ← ⟨name: "South", x: 1‿2, y: 2‿0⟩
    a ← std.ui.chart.Line seriesOne
    b ← std.ui.chart.Line seriesTwo
    chart ← ⟨title: "Samples", summary: "Two sites", series: a‿b⟩
    mode ≡ "stack" : std.ui.Chart chart ∪ ⟨id: "sites", stacked: true, visibility: m std.ui.Bind ⟨key: "shown"⟩,
        series: (std.ui.chart.Bars seriesOne)‿(std.ui.chart.Bars seriesTwo)⟩
    mode ≡ "emptyChart" : std.ui.Chart chart ∪ ⟨visibility: ⟨value: false‿false⟩⟩
    mode ≡ "maskSize" : std.ui.Chart chart ∪ ⟨visibility: ⟨value: [true]⟩⟩
    mode ≡ "stackLines" : std.ui.Chart chart ∪ ⟨stacked: true⟩
    mode ≡ "chartNames" : std.ui.Chart chart ∪ ⟨series: a‿a⟩
    mode ≡ "chartCursor" : std.ui.Chart chart ∪ ⟨cursor: ⟨value: 2⟩⟩
    mode ≡ "chartAxis" : std.ui.Chart chart ∪ ⟨series: a‿(std.ui.chart.Line seriesTwo ∪ ⟨x: 2‿3⟩)⟩
    mode ≡ "chartOrder" : std.ui.Chart chart ∪ ⟨series: (std.ui.chart.Line seriesOne ∪ ⟨x: 2‿2⟩)‿b⟩
    mode ≡ "chartInk" : std.ui.Chart chart ∪ ⟨series: a‿(std.ui.chart.Line seriesTwo ∪ ⟨color: "red"⟩)⟩
    facet ← ⟨key: "name", label: "Member", by: _.name⟩
    filters ← options ∪ ⟨facets: [facet]⟩
    Member n ← ⟨id: n, name: std.text.Show n⟩
    col ← ⟨heading: "Member", value: _.name, weight: 64, minimum: 32⟩
    keyColumn ← ⟨heading: "ID", value: _.id, align: "end", weight: 1, minimum: 4096⟩
    Columns xs ← std.ui.Table ⟨rows: rows, columns: xs⟩
    Progress span ← "Member " , std.text.Show span.last
    mode ≡ "table" : std.ui.Collection filters ∪ ⟨table: ⟨columns: (⊂ col)‿(⊂ keyColumn)⟩,
        labels: ⟨next: "More", status: Progress⟩⟩
    mode ≡ "pagerNext" : std.ui.Collection options ∪ ⟨labels: ⟨next: " "⟩⟩
    mode ≡ "pagerStatus" : std.ui.Collection options ∪ ⟨labels: ⟨status: {""}⟩⟩
    mode ≡ "zeroColumns" : Columns (0 ↑ [col])
    mode ≡ "tooManyColumns" : Columns ([513] ▽ [col])
    mode ≡ "columnWeight" : Columns [col ∪ ⟨weight: 0⟩]
    mode ≡ "heavyColumn" : Columns [col ∪ ⟨weight: 65⟩]
    mode ≡ "shortColumn" : Columns [col ∪ ⟨minimum: 31⟩]
    mode ≡ "wideColumn" : Columns [col ∪ ⟨minimum: 4097⟩]
    mode ≡ "firstAlign" : Columns [keyColumn]
    mode ≡ "badAlign" : Columns [col ∪ ⟨align: "float"⟩]
    mode ≡ "duplicateFacet" : std.ui.Collection options ∪ ⟨facets: facet‿facet⟩
    mode ≡ "manyFacets" : std.ui.Collection options ∪ ⟨facets: [13] ▽ [facet]⟩
    mode ≡ "manyCategories" : std.ui.Collection filters ∪ ⟨rows: Member¨ ⍳ 128⟩
    mode ≡ "badCategory" : std.ui.Collection filters ∪ ⟨rows: [⟨id: 3, name: ""⟩]⟩
    mode ≡ "badFilters" : std.ui.Collection filters ∪ ⟨value: ⟨facets: [1]⟩⟩
    mode ≡ "conflict" : std.ui.Collection options ∪ ⟨draw: std.ui.Text⟩
    mode ≡ "selectMode" : std.ui.Collection options ∪ ⟨selectionMode: "all"⟩
    mode ≡ "selectPage" : std.ui.Collection options ∪ ⟨table: ⟨page: ⟨⟩⟩⟩
    mode ≡ "duplicateRow" : std.ui.Collection options ∪ ⟨rows: (rows , rows)⟩
    mode ≡ "rowKey" : std.ui.Collection options ∪ ⟨table: ⟨key: "missing"⟩⟩
    mode ≡ "singleKeys" : std.ui.Collection options ∪ ⟨value: ⟨selection: 7‿8⟩, selectionMode: "single"⟩
    mode ≡ "missingPath" : std.ui.TextField m std.ui.Bind ⟨key: "where", field: _.contact.city, label: "Unknown"⟩
    mode ≡ "emptyKey" : std.ui.TextField m std.ui.Bind ⟨key: "", field: _.amount, label: "Unknown"⟩
    mode ≡ "binding" : std.ui.TextField m std.ui.Bind ⟨key: "missing", label: "Unknown"⟩
    mode ≡ "forged" : ⊂ ⟨kind: "style", properties: ⟨palette: ⟨ink: "red;background:red"⟩, child: title⟩⟩
    bounds ← ⟨key: "amount", label: "Level", min: ¯1000000000, max: 1000000000, step: 2000⟩
    slider ← std.ui.Slider m std.ui.Bind bounds
    toggle ← std.ui.Switch m std.ui.Bind ⟨key: "night", label: "Night"⟩
    std.ui.Theme ⟨gap: 64, radius: 0, child: std.ui.Column title‿slider‿toggle⟩

⎕ Main env ⇐
    name ← env.argv[0]
    Draw m ← name Make m
    Options test ←
        test ≡ "emptyMark" : ⟨icon: b""⟩
        test ≡ "wideMark" : ⟨icon: 1‿2‿4 ⍴ [8] ▽ [0u8]⟩
        test ≡ "largeMark" : ⟨icon: 513‿513‿4 ⍴ [1052676] ▽ [0u8]⟩
        test ≡ "noMark" : ⟨icon: 0‿0‿4 ⍴ [0] ▽ [0u8]⟩
        test ≡ "rgbMark" : ⟨icon: 2‿2‿3 ⍴ [12] ▽ [0u8]⟩
        test ≡ "integerMark" : ⟨icon: 2‿2‿4 ⍴ [16] ▽ [0]⟩
        test ≡ "size" : ⟨size: 240‿159⟩
        test ≡ "minimum" : ⟨size: 640‿400, minimum: 641‿400⟩
        test ≡ "width" : ⟨minimum: 8193‿400⟩
        test ≡ "shape" : ⟨size: 800‿600‿400⟩
        ⟨⟩
    program ← std.ui.App (Options name) ∪ ⟨draw: Draw, initial: initial⟩
    ⎕ Choose port ←
        Send ← port.send
        a ← ⎕ Send ⟨key: "roster.table", select: 0⟩
        b ← ⎕ Send ⟨key: "roster.next", press: ⟨⟩⟩
        c ← ⎕ Send ⟨key: "roster.selectPage", press: ⟨⟩⟩
        d ← ⎕ Send ⟨key: "roster_query", change: "kim"⟩
        row ← ⎕ Send ⟨key: "roster.table", row: 0⟩
        empty ← ⎕ Send ⟨key: "roster.filter.name", change: "=Sam"⟩
        reset ← ⎕ Send ⟨key: "roster.reset", press: ⟨⟩⟩
        again ← ⎕ Send ⟨key: "roster.table", row: 0⟩
        none ← "0 results" ∊ empty.windows[0].nodes.label
        values ← (row.columns ≡ "Member"‿"ID") ∧ row.cells ≡ "Kim"‿"7"
        labels ← b.windows[0].nodes.label
        pager ← ∧/ "Previous"‿"More"‿"Member 2" ∊ labels
        pager ∧ values ∧ row.selected ∧ none ∧ again.selected ∧ reset.model.roster.selection ≡ 7‿8
    ⎕ Plot port ←
        Send ← port.send
        toggle ← ⎕ Send ⟨key: "shown.1", press: ⟨⟩⟩
        sample ← ⎕ Send ⟨key: "sites", row: 0⟩
        nodes ← toggle.windows[0].nodes
        locked ← [false] ≡ nodes.enabled[nodes.key = "shown.0"]
        locked ∧ (sample.cells ≡ "1"‿"3"‿"2") ∧ toggle.model.shown ≡ true‿false
    ⎕ Members port ←
        Send ← port.send
        a ← ⎕ Send ⟨shortcut: "Ctrl+B"⟩
        b ← ⎕ Send ⟨key: "find", change: "LU"⟩
        c ← ⎕ Send ⟨key: "members.all", press: ⟨⟩⟩
        d ← ⎕ Send ⟨key: "nav", press: ⟨⟩⟩
        e ← ⎕ Send ⟨key: "page.to.notes", press: ⟨⟩⟩
        hidden ← ¬ "page.to.notes" ∊ a.windows[0].nodes.key
        hidden ∧ e.model.nav ∧ (e.model.page ≡ "notes") ∧ e.model.members ≡ "x"‿"y"‿"z"
    ⎕ Order port ←
        Send ← port.send
        a ← ⎕ Send ⟨key: "deck.last", press: ⟨⟩⟩
        b ← ⎕ Send ⟨shortcut: "Alt+U"⟩
        c ← ⎕ Send ⟨key: "deck.first", press: ⟨⟩⟩
        keys ← b.model.deck.rows.key
        (a.model.deck.rows[63].key ≡ "item0") ∧ (keys[1‿62] ≡ "item1"‿"item0") ∧ c.model.deck.rows ≡ allRows
    ⎕ Fill port ←
        Send ← port.send
        a ← ⎕ Send ⟨key: "find", change: " "⟩
        b ← ⎕ Send ⟨key: "save", press: ⟨⟩⟩
        c ← ⎕ Send ⟨key: "find", change: "ab"⟩
        d ← ⎕ Send ⟨key: "save", press: ⟨⟩⟩
        e ← ⎕ Send ⟨key: "find", change: "é"⟩
        f ← ⎕ Send ⟨key: "save", press: ⟨⟩⟩
        blank ← "Name is required." ∊ a.windows[0].nodes.description
        long ← "Check the length of Name." ∊ c.windows[0].nodes.description
        blank ∧ long ∧ (¬ b.model.night) ∧ (¬ d.model.night) ∧ f.model.night
    ⎕ Stay port ←
        Send ← port.send
        a ← ⎕ Send ⟨key: "when.edge", change: "end"⟩
        b ← ⎕ Send ⟨key: "when.day.2024-02-29", focus: ⟨⟩⟩
        c ← ⎕ Send ⟨move: "next"⟩
        d ← ⎕ Send ⟨key: "when.edge", change: "start"⟩
        e ← ⎕ Send ⟨key: "when.next", press: ⟨⟩⟩
        dates ← (c.model.when.start ≡ day) ∧ c.model.when.end ≡ ⟨year: 2024, month: 3, day: 1⟩
        dates ∧ (e.model.when.start ≡ e.model.when.end) ∧ e.model.when.start.day = 29
    ⎕ Test port ←
        name ≡ "period" : ⎕ Stay port
        name ≡ "inline" : ⎕ Fill port
        name ≡ "deck" : ⎕ Order port
        name ≡ "navigation" : ⎕ Members port
        name ≡ "stack" : ⎕ Plot port
        name ≡ "table" : ⎕ Choose port
        Send ← port.send
        name ≡ "patch" : ⎕ Send ⟨event: ⟨missed: 1⟩⟩
        name ≡ "off-step" : ⎕ Send ⟨key: "amount", change: 5⟩
        low ← ⎕ Send ⟨key: "amount", change: ¯1000000000⟩
        night ← ⎕ Send ⟨key: "night", press: ⟨⟩⟩
        high ← ⎕ Send ⟨key: "amount", change: 1000000000⟩
        ⟨low: low.model.amount, high: high.model.amount, night: high.model.night⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: program, run: Test⟩
    Passed result ←
        name ∊ "table"‿"stack"‿"navigation"‿"deck"‿"inline"‿"period" : result
        (result.low = ¯1000000000) ∧ (result.high = 1000000000) ∧ result.night
    ok ← Passed session.reply
    _ ← ⎕ std.io.console.Print ok
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, input, fmt.Sprintf("ui%d", k), append([]string{"--grant", "argv", "--grant", "stdout"}, mode...)...)
		for _, name := range []string{"valid", "table", "stack", "navigation", "deck", "inline", "period"} {
			out, diagnostic := i.invoke(t, exe, "", 0, name)
			if out != "true\n" || diagnostic != "" {
				t.Fatalf("%s mode %d: %q, %q", name, k, out, diagnostic)
			}
		}
		for _, tc := range []struct{ name, why string }{
			{"accent", "expected a #RRGGBB colour"},
			{"rgb", "expected a #RRGGBB colour"},
			{"palette", "unknown palette colour"},
			{"preset", "unknown palette preset"},
			{"mode", "expected a light or dark theme"},
			{"symbol", "unknown icon name"},
			{"icon", "expected an icon size"},
			{"both", "choose either name or pixels"},
			{"strokes", "icon coordinate outside the grid"},
			{"density", "unknown control density"},
			{"font", "unknown font family"},
			{"fontSize", "expected a font size"},
			{"page", "unknown current page"},
			{"rail", "missing or duplicate page key"},
			{"route", "page needs a target or a change builder"},
			{"position", "expected side or top navigation"},
			{"navKey", "navigation needs a distinct control key"},
			{"navFlag", "navigation needs a bound flag"},
			{"queryKey", "checklist search needs a distinct key"},
			{"query", "checklist search needs a bound query"},
			{"columns", "expected 1 to 12 checklist columns"},
			{"minimumChoice", "checklist selection outside its bounds"},
			{"maximumChoice", "invalid checklist bounds"},
			{"duplicateOrder", "missing or duplicate reorder key"},
			{"orderEmpty", "expected 1 to 64 reorder rows"},
			{"orderLimit", "expected 1 to 64 reorder rows"},
			{"orderUnknown", "unknown current reorder key"},
			{"orderLabel", "expected a reorder row label"},
			{"metricTrend", "a metric trend needs a label"},
			{"dialog", "expected a dialog width"},
			{"focus", "invalid initial dialog focus"},
			{"emptyForm", "expected 1 to 128 form fields"},
			{"repeated", "missing or duplicate form field"},
			{"absent", "form field missing from the model"},
			{"rule", "form rule has no matching field"},
			{"fieldCount", "expected two form length limits"},
			{"fieldRange", "invalid form length range"},
			{"fieldNegative", "invalid form length range"},
			{"fieldText", "a form length needs text"},
			{"fieldRequired", "required expects text, a flag or a selection vector"},
			{"orders", "missing or duplicate collection order"},
			{"shortWizard", "expected 2 to 32 wizard steps"},
			{"wizardStep", "wizard step outside"},
			{"stepContent", "each wizard step"},
			{"nestedSubmit", "submit belongs on the wizard"},
			{"colorHex", "expected a #RRGGBB colour"},
			{"colorNames", "expected three channel labels"},
			{"colorRepeat", "duplicate colour swatch"},
			{"folded", "missing or duplicate section key"},
			{"expanded", "unknown accordion section"},
			{"order", "unknown collection order"},
			{"cut", "expected a collection page boundary"},
			{"many", "expected 1 to 1000 rows"},
			{"commands", "missing or duplicate command key"},
			{"limitCommands", "expected 1 to 16 visible commands"},
			{"cursor", "negative command cursor"},
			{"radius", "expected corner radius"},
			{"size", "window dimensions outside"},
			{"minimum", "window size below the minimum"},
			{"emptyMark", "expected SVG window icon bytes"},
			{"wideMark", "expected a square window icon"},
			{"largeMark", "expected a square window icon"},
			{"noMark", "expected a square window icon"},
			{"rgbMark", "expected window icon pixels in RGBA8"},
			{"integerMark", "expected window icon pixels in RGBA8"},
			{"width", "window dimensions outside"},
			{"shape", "expected window width and height"},
			{"tiles", "expected 1 to 12 columns"},
			{"grid", "expected a tile minimum"},
			{"purpose", "unknown text field purpose"},
			{"fill", "unknown autocomplete setting"},
			{"avatar", "an avatar needs a name"},
			{"area", "expected a text area height"},
			{"variant", "unknown button variant"},
			{"step", "positive step"},
			{"limit", "at most one million steps"},
			{"end", "off step"},
			{"off-step", "invalid slider movement"},
			{"choice", "duplicate selection key"},
			{"check", "duplicate checklist option"},
			{"calendar", "calendar selection outside the date range"},
			{"periodStart", "a calendar range needs start and end"},
			{"periodOrder", "calendar start after end"},
			{"periodEndpoint", "unknown calendar endpoint"},
			{"periodInactive", "calendar selection outside the date range"},
			{"periodLabels", "expected three distinct calendar range labels"},
			{"leap", "invalid calendar date"},
			{"binding", "missing field for control binding"},
			{"countStep", "counter value or end off step"},
			{"countOver", "counter value outside its bounds"},
			{"countManual", "a bounded counter needs a change builder"},
			{"countMixed", "choose either change or separate counter events"},
			{"rowCount", "expected a row weight for each of 1 to 12 children"},
			{"rowZero", "expected row weights from 1 to 64"},
			{"rowLarge", "expected row weights from 1 to 64"},
			{"rowMinimum", "expected a row minimum from 24 to 4096"},
			{"rowForged", "invalid row track"},
			{"suggestRepeat", "duplicate text suggestion"},
			{"suggestLines", "expected a single-line suggestion of 1 to 256 bytes"},
			{"suggestBlank", "expected a single-line suggestion of 1 to 256 bytes"},
			{"suggestLong", "expected a single-line suggestion of 1 to 256 bytes"},
			{"suggestMany", "expected up to 256 text suggestions"},
			{"suggestPassword", "suggestions need an editable non-password field"},
			{"suggestLocked", "suggestions need an editable non-password field"},
			{"hour", "expected a valid 24-hour time"},
			{"minute", "expected a valid 24-hour time"},
			{"second", "expected a valid 24-hour time"},
			{"clockZero", "expected a time step from 1 to 60"},
			{"clockStep", "a time step must divide 60"},
			{"clockOff", "time value off step"},
			{"clockLabels", "expected a label for each time field"},
			{"historyZero", "expected a history limit of 1 to 1024 edits"},
			{"historyLimit", "expected a history limit of 1 to 1024 edits"},
			{"historyOverflow", "history exceeds its edit limit"},
			{"historyStack", "expected a vector of boxed snapshots"},
			{"historyFlags", "history flags disagree with its snapshots"},
			{"identity", "a table needs a key or an id field"},
			{"zeroColumns", "expected 1 to 512 table columns"},
			{"tooManyColumns", "expected 1 to 512 table columns"},
			{"pagerNext", "expected nonblank pager text"},
			{"pagerStatus", "expected nonblank pager text"},
			{"columnWeight", "expected table column weights from 1 to 64"},
			{"heavyColumn", "expected table column weights from 1 to 64"},
			{"shortColumn", "expected table column minimum from 32 to 4096"},
			{"wideColumn", "expected table column minimum from 32 to 4096"},
			{"firstAlign", "the first table column uses start alignment"},
			{"badAlign", "unknown table column alignment"},
			{"emptyChart", "a chart needs a visible series"},
			{"maskSize", "expected a visibility flag for every series"},
			{"stackLines", "stacking needs at least two bar series"},
			{"chartNames", "expected distinct comparison names"},
			{"chartCursor", "chart cursor outside the source rows"},
			{"chartAxis", "comparison series must share horizontal samples"},
			{"chartOrder", "comparison coordinates must increase"},
			{"chartInk", "expected a #RRGGBB colour"},
			{"duplicateFacet", "missing or duplicate collection filter key"},
			{"manyFacets", "expected up to 12 collection filters"},
			{"manyCategories", "expected up to 127 collection categories"},
			{"badCategory", "expected nonempty text categories"},
			{"badFilters", "expected collection filter values"},
			{"conflict", "a collection needs either draw or table"},
			{"duplicateRow", "expected unique collection row keys"},
			{"rowKey", "missing collection row key"},
			{"selectMode", "unknown collection selection mode"},
			{"selectPage", "collection owns table rows, paging and selection"},
			{"singleKeys", "invalid collection selection"},
			{"missingPath", "missing field for control binding"},
			{"emptyKey", "a control binding needs a key"},
			{"patch", "unknown field in a record patch"},
			{"forged", "invalid UI colour"},
		} {
			t.Run(fmt.Sprintf("%d/%s", k, tc.name), func(t *testing.T) {
				out, err := i.invoke(t, exe, "", 1, tc.name)
				if out != "" {
					t.Fatalf("unexpected output %q", out)
				}
				requireText(t, err, tc.why)
			})
		}
	}
}

func TestUIInterfaceGuide(t *testing.T) {
	env := installed(t)
	blocks := guideListings(t, env.libraryGuide("ui/interfaces.md"))
	for _, mode := range bothModes {
		env.test(t, env.write(t, strings.Join(blocks, "\n\n")), 6, mode...)
	}
}

// Denial takes place before any native picker or clipboard is opened.
// Exercise both paths even on builders with no graphical session.
func TestUIDesktopGrants(t *testing.T) {
	env := installed(t)
	for k, mode := range bothModes {
		exe := env.build(t, fixture(t, "fixtures/ui/services"), fmt.Sprintf("services%d", k),
			append([]string{"--grant", "argv", "--grant", "stdout", "--grant", "picker",
				"--grant", "clipboard", "--grant", "window=hidden"}, mode...)...)
		env.success(t, exe, "", "")
	}
}
