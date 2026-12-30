# UI and site frameworks

[Library](../README.md) · [Interface guide](../guides/ui/interfaces.md) · [Catalog](README.md) · [Index of names](../modules.md#ui) · [Starter projects](../../guides/starters/README.md) · [Desktop starter](../../../tools/starters/templates/desktop/README.md) · [Form rules](application.md#forms-and-validation) · [Bundled renderers](../maintainers/distribution.md) · [UI tests](practice.md)

A button describes an action. A field describes how an edit becomes an event. A grid describes an array and its labels. The **application owns the model**. The toolkit handles layout, focus, text input, accessibility and event delivery. Both the native renderer and the server-rendered site must be usable from the default installation.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| ui.nodes | ui/views | C | - | pure | Text Button Counter Grid |
| ui.groups | ui/views | C | ui.nodes | pure | Column List |
| ui.loop | ui/views | C | ui.groups text.clusters text.join text.units text.search text.layout.runs text.layout.breaks text.layout.lines text.segment.words text.words text.bidi.operations text.segment.sentences | window | Run |
| ui.layout | ui/views | D | ui.groups | pure | Row Panel Scroll Split Stack Tabs |
| ui.input | ui/views | D | ui.nodes formats.json.limited text.units | pure | TextField NumberField CheckBox Select DateField |
| ui.actions | ui/views | D | ui.nodes | pure | Menu Toolbar Dialog Link Progress |
| ui.table | ui/views | D | ui.nodes | pure | Table Tree |
| ui.feedback | ui/views | D | ui.nodes | pure | Enabled Error Live Focus |
| ui.style | ui/views | D | ui.nodes bytes.base | pure | Theme Style Icon Image |
| ui.plot | ui/views | D | ui.nodes ui.chart.series ui.controls ui.responsive ui.style text.show text.units text.search text.words | pure | Chart |
| ui.trends | ui/views | D | ui.chart.series ui.nodes ui.responsive | pure | Sparkline AxisControls |
| ui.validation | ui/views | D | ui.feedback text.join | pure | Validated |
| ui.pager | ui/views | D | ui.feedback ui.layout ui.table text.show | pure | Pager |
| ui.commands | ui/views | D | ui.actions ui.controls ui.feedback ui.style text.show text.search text.unicode text.words | pure | CommandPalette |
| ui.form | ui/views | D | ui.app ui.validation ui.responsive web.form.rules web.form.length web.form.check text.words | pure | Form |
| ui.wizard | ui/views | D | ui.form ui.navigation ui.feedback ui.style | pure | Wizard |
| ui.collection | ui/views | D | ui.controls ui.patterns ui.pager ui.responsive ui.table data.table.report text.search text.unicode text.words | pure | Collection |
| ui.app | ui/views | D | ui.groups text.join text.search | pure | App Bind |
| ui.history.edits | ui/views | D | - | pure | Start Record Undo Redo |
| ui.icons | ui/views | D | ui.style | pure | iconNames |
| ui.calendar | ui/views | D | ui.controls ui.style calendar.days calendar.wire text.show | pure | Calendar |
| ui.time | ui/views | D | ui.input ui.layout text.show text.join text.units | pure | TimePicker |
| ui.navigation | ui/views | D | ui.content ui.actions ui.responsive text.show | pure | Breadcrumbs Steps |
| ui.shell | ui/views | D | ui.actions ui.layout ui.responsive ui.style ui.content ui.app text.words | pure | Shell |
| ui.palette | ui/views | D | bytes.base math.number.convert text.units | pure | Palette |
| ui.content | ui/views | D | ui.nodes text.case text.clusters text.words | pure | Heading Badge Avatar Divider Space |
| ui.responsive | ui/views | D | ui.groups | pure | Container Tiles Flow Card Callout |
| ui.controls | ui/views | D | ui.input | pure | SearchField TextArea Switch RadioGroup Segmented Slider Disclosure Accordion |
| ui.reorder | ui/views | D | ui.feedback ui.layout ui.responsive ui.content ui.style text.show text.words | pure | ReorderList |
| ui.checklist | ui/views | D | ui.controls ui.feedback ui.layout ui.responsive text.show text.search text.unicode text.words | pure | CheckList |
| ui.color | ui/views | D | ui.palette ui.style ui.controls ui.responsive text.units | pure | ColorPicker |
| ui.patterns | ui/views | D | ui.content ui.style ui.responsive ui.trends text.show text.words | pure | Metric EmptyState |
| ui.chart.series | ui/charts | D | array.axes | pure | Line Bars Scatter Histogram Heatmap BoxPlot Contours Navigate |
| ui.desktop.transition | ui/desktop | D | - | pure | Stay Next Later Cancel |
| ui.desktop.app | ui/desktop | D | ui.desktop.transition ui.layout | pure | Window Program |
| ui.desktop.loop | ui/desktop | D | ui.desktop.app text.clusters text.join text.units text.search text.layout.runs text.layout.breaks text.layout.lines text.segment.words text.words text.bidi.operations text.segment.sentences | window | Run |
| ui.desktop.system | ui/desktop | D | text.units | picker | PickFile SaveFile |
| ui.desktop.clipboard | ui/desktop | D | - | clipboard | ReadClipboard WriteClipboard |
| tui.views | ui/tui | D | ui.nodes | pure | Rows Columns Paragraph Grid Window |
| tui.frame | ui/tui | D | tui.views text.width.cells text.width.lines text.clusters text.segment.words text.words text.fields text.repeat text.join text.show text.units | pure | Start Step Snapshot |
| tui.output | ui/tui | D | tui.frame text.units text.show text.join | pure | Diff |
| tui.input | ui/tui | D | text.units text.search text.case | pure | Decode |
| tui.loop | ui/tui | D | tui.frame tui.output tui.input io.console.terminal io.bytes task.using | terminal | Run |
| web.site.output | web/site | D | ui.layout web.api.response text.join text.units text.search bytes.base media.png.codec | pure | Render |
| web.site.page | web/site | D | web.api.route web.site.output | pure | Page |
| web.site.submit | web/site | D | web.site.page web.form.check | pure | Submit |
| web.site.screen | web/site | D | web.site.page web.site.submit uri.parts | pure | Screen |

## Example · Check the chart data before drawing

A histogram has one fewer interval than edges. A sample at the final edge belongs to the last bin.

```hapanta
"All samples are accounted for" ⊨
    data ← ¯2‿0‿4‿5‿10‿11
    bins ← ⊃ std.ui.chart.Histogram ⟨edges: 0‿5‿10, values: data⟩
    bins.counts ≡ 2‿2
    bins.underflow ≡ 1
    bins.overflow ≡ 1
    heat ← ⊃ std.ui.chart.Heatmap ⟨values: 2‿3 ⍴ data, low: 0, high: 10⟩
    (, heat.levels)[0] = 0
    (≢ data) = bins.underflow + bins.overflow + +/ bins.counts
```

The first interval contains 0 and 4. The value 5 starts the second interval, which also includes 10. The two outliers have separate counts. A UI can now present these results without recomputing the data policy.

## One window

For a first application try the [desktop starter](../../../tools/starters/templates/desktop/README.md). `std.ui.App ⟨initial,draw⟩` accepts a record as the initial model. Its default update merges a record of field replacements and rejects any unknown field. An optional pure two-argument `update` can implement different transitions. `model std.ui.Bind ⟨key,label⟩` derives the value and a one-field change event from a direct field of the model. Include `items` to bind a selection instead. Use explicit events for dependent updates.

Both `std.ui.Run` and `std.ui.desktop.Window` accept optional `size` and `minimum` pairs in logical pixels for the outer window frame. Use a width from 240 to 8,192 and a height from 160 to 8,192. The initial size must fit the supplied minimum. The host requests these sizes subject to screen and window manager limits. Set `centered: true` to request a centered frame. By default the operating system chooses the starting position. Redrawing the view preserves the position chosen by the user.

The two window runners use the current graphical session. Windows uses system controls. Linux uses X11 or XWayland with Xft, a 24 or 32 bit display and installed fonts. macOS uses AppKit on the main thread. A missing display can produce `unavailable`. The [display rules](../../../library/packages/ui/windows/surface.hap) accept font measurements and input events and compute wrapping, column tracks, keyboard actions, selection boundaries and snapped values. For captions on Linux and macOS, the host measures each grapheme in the selected font. The window uses `std.text.layout.Measure` and `std.text.layout.Wrap` to break paragraphs into lines. A word too wide for a line can split between graphemes. A single grapheme wider than the control takes a clipped line of its own. The test window can exercise the model without opening a display.

All three native hosts use the [same type scale and captions](../../../library/packages/ui/windows/surface.hap). The size of body text controls headings, labels, captions and the large value on a metric. An accelerator stays in the routing table with its original spelling. Desktop captions show `Ctrl` and `Alt` on Windows and Linux, and `Cmd` and `Opt` on macOS. Progress captions include the percentage or an ellipsis for indeterminate work.

Linux and macOS use `std.text.segment.Words` for word movement, deletion and double-click selection. A cursor can only stop between graphemes. Word movement skips whitespace. Triple-click selects the text between explicit line breaks. An editable line uses the opportunities from `std.text.layout.Breaks` and retains every space for cursor movement. End and Shift+Home select the current visual row even when the next row begins at the same text position. Multiple clicks in a masked field select the entire value without revealing word boundaries.

The [display text rules](../../../library/packages/ui/windows/writing.hap) use `std.text.bidi.Reorder` on grapheme bases for a single line of up to 8,192 Unicode scalars. X11 paints the visual order. AppKit draws the original string with its own text system. Both use measured positions for editor hit testing, horizontal movement and selection. Model values, clipboard data and accessibility stay in logical order. Unsupported direction controls and longer lines keep their original order on X11. The Xft renderer does not provide complex script shaping.

Linux reads the Xft DPI setting at startup. The X11 and AppKit renderers expose named controls, enabled and checked state, focus, bounds, help text and supported actions to AT-SPI or AppKit accessibility. A password has no accessible value. A modal replaces the accessible contents until dismissal. On Linux the accessibility bus must already be enabled. A request to focus or activate a control is checked against the current window and cannot grant clipboard or file access.

An unmasked field shares its logical text, caret and single selection with the native reader, even when the field is read-only. Linux AT-SPI indexes Unicode scalars. Its text interface returns character, word, sentence, visual line and paragraph ranges using the [display rules](../../../library/packages/ui/windows/surface.hap), including `std.text.segment.Sentences`. AppKit uses UTF-16 indices for text ranges and marked input. Both readers can look up the screen bounds of visible text and the first index of the grapheme at a point. A base character and its combining accents share one rectangle. Only grapheme boundaries are valid for changing a selection. The display discards a pending range after the field is replaced or remeasured.

A native reader can query the limits and current value of a slider, a split divider or a determinate progress bar. Slider and divider requests take integer positions inside the range. The window uses the same step rule as pointer input. Progress is read-only and has no numeric value while indeterminate.

Text input in the Linux and macOS renderers keeps up to 32 changes for the last edited field in each window. Undo and redo restore the text and selection. An edit after undo clears the redo branch. The [bounded snapshot stack](../../../library/packages/ui/windows/snapshots.hap) is also used by `std.ui.history`. Password and read-only fields never record drafts. Application undo remains under model control.

Set `icon` once on the program passed to `std.ui.Run` or `std.ui.desktop.Program`. For all desktops, supply a square, straight-alpha RGBA8 array shaped `side‿side‿4`. Each side can be 1 to 512 pixels. The [desktop starter](../../../tools/starters/templates/desktop/main.hap) takes its icon from [a package resource](../../../tools/starters/templates/desktop/package.hap). Windows supplies both icon sizes to the window manager. X11 publishes `_NET_WM_ICON` for every window. AppKit uses one image for the application and its minimized windows. The desktop environment decides where the icon appears.

The [desktop starter](../../../tools/starters/templates/desktop/README.md) uses [a navigation shell](../../../tools/starters/templates/desktop/views/shell.hap) with appearance settings. Its [native entry](../../../tools/starters/templates/desktop/main.hap) supplies the bundled SVG through the optional `icon` field of the window program. Use a square SVG with a viewBox, up to 1 MiB of UTF-8 bytes. Windows renders small and large icons for the current display scale. Unsupported SVG rendering falls back to the system window icon.

`⎕ window std.ui.Run ⟨initial,draw,update⟩` draws the initial model. For each admitted event, perform `model Update event` once, install the returned model and redraw. Never run two updates against one snapshot implicitly. Closing stops admission, joins or cancels active work and releases resources. Return `closed` with the last completed model or `unavailable` with unit. No lost write can be declared undone by closing a window.

This simple serial loop also supports the [existing Dispatch screen](../../../compiler/tests/regression/workspace/dispatch/screen.hap). Choose the [desktop program](#desktop-programs) when edits must remain responsive during a slow request. Both use the same view values and deliver the same control events.

| Pure call on `std.ui` | Meaning |
| --- | --- |
| `Text s` | Static text, exposed under its actual accessible text. |
| `Button ⟨label,event⟩` | Labeled action. Enabled buttons show a pointing hand on hover. Each activation yields its supplied event once. Drawing cannot activate it. |
| `Counter ⟨label,value,up,down⟩` | Present an exact integer. Supply independent events for model-defined increments. With a change builder the counter takes the same bounds and step as a slider, disables the end buttons and submits one integer on a site. |
| `Grid ⟨cells,labels⟩` | Rank-two values with one text label per leading-axis position. Enforce shared row extent and name when named. Preserve row and column order, including empty grids. |
| `Column children` and `List children` | Ordered positional vector of view values. An empty list is legal. List semantics survive visual styling. |

Controls inhabit one view form with a shared application event family. Every path to an enabled action yields a declared event. Mixed event payloads use alternatives. Reject a view containing a live resource, an unsupported action or an effectful draw verb. Rendering a second time must produce no additional work requests.

## Layout, theme and navigation

`Shell` supports a resizable side menu, a wrapping top menu and a bound visibility toggle that stays active while collapsed. `ReorderList` takes a bound record of one to 64 keyed rows and an optional current key. First, last and relative moves keep pinned indexes fixed. Keyed actions and movement shortcuts target the same record after it moves. `CheckList` can filter up to 128 choices, enforce inclusive selection bounds and apply bulk changes to enabled matches only. `Metric` accepts an optional icon, formatter and labelled sparkline. See the [control guide](../guides/ui/interfaces.md#arrange-a-list).

`Row` and `Column` arrange children along the writing direction and block direction. `Panel` associates a title and landmark with its content. `Scroll` declares an axis and viewport. `Split` allocates two resizable panes with minimum sizes. `Stack` overlays children with explicit reading and hit order. `Tabs` has stable tab keys, a selected key, labeled panels and a selection event. Keyboard traversal and selection are distinct.

`Container` centers a content column up to a maximum width. `Tiles` fits up to 12 equal-width columns against the supplied minimum, and `Flow` wraps controls at preferred widths. `Card` groups content with an outline, raised or filled surface. `Shell` pairs a navigation rail with the active content in a responsive split. Page items have unique keys and labels, an optional icon and a local `target` for web navigation. The desktop change builder receives the activated key.

Give `Theme` or `Style` a `tokens` record or set the properties directly. An explicit property wins. Starting a light or dark mode resolves a complete palette. A local color override inherits the remaining colors. `Palette` derives the text colors for filled buttons and an accent foreground. See [token ranges and layout choices](../guides/ui/interfaces.md#customize-a-theme). `Button` accepts one of `primary`, `secondary`, `quiet` and `danger`. `Heading` preserves level independently of `type`. `Metric`, `Callout`, `EmptyState`, `Avatar`, `Badge`, `Steps` and `Breadcrumbs` include text alongside their visual cues.

- Measure from content under finite constraints. Arrange in logical units. Use visible overflow, wrapping or explicit scrolling on narrow windows. Never truncate the only accessible label. Recompute on font, scale, writing direction and viewport changes.
- `Theme` scopes semantic color, spacing, typography, focus and motion tokens. `Style` applies local presentation overrides. Keep system contrast, text scaling and reduced-motion preferences effective. Application styling cannot suppress meaning, focus indication or input semantics.
- `iconNames` lists the built-in vector symbols for `Icon` and the optional `icon` of a command. `Icon` and `Image` accept approved resources with intrinsic dimensions and text alternatives, or an explicit decorative designation. Building a view cannot fetch a URL or open a file. Decode under pixel and byte budgets outside the drawing pass.
- `Menu` and `Toolbar` group commands with labels, enabled state and conflict-checked accelerators. `Link` names a validated destination. `Dialog` expresses a modal question with dismiss and default actions, focus containment and return focus. `Progress` exposes determinate progress or an explicit indeterminate state. Do not start a timer while drawing.

Stable keys identify logical siblings across filters and reorders. Validate uniqueness before replacing the previous view. A replacement with a different control kind resets incompatible local presentation state. Removing the focused node moves focus predictably to a surviving target and announces the change. A new locale or sort order cannot silently retarget an edit to another entity.

## Editing and feedback

```hapanta fragment
Changed value ← ⟨changed: value⟩
Name m ← std.ui.TextField ⟨key: "name", label: "Plan name", value: m.name, change: Changed⟩
```

| Control or wrapper | Event contract |
| --- | --- |
| `TextField` | `purpose` selects ordinary text, email, telephone, URL or password input. Optional single-line suggestions leave the text editable. Read-only editors stay selectable. Password drafts are omitted from HTML and fixture control values. The application still owns the model. A bounded text buffer with selection, undo, paste and input-method composition. Deliver committed text using the pure event builder. Preserve composition through unrelated redraws. |
| `SearchField` and `TextArea` | Draft text, including an empty search. An editor with 2 to 32 rows inserts a newline on Return. |
| `RadioGroup` and `Segmented` | One stable option key. A group has 1 to 128 distinct choices. |
| `CheckList` | A vector of selected keys in option order. Each checkbox has the key `prefix_item`. |
| `Switch` and `Disclosure` | A boolean change. The disclosure controls an optional section on desktop. Browsers expand it locally. |
| `Slider` | Integer range from −1,000,000,000 to 1,000,000,000 with a positive step. Both ends and the selected value must land on the step grid, with at most a million intervals. Set `showValue: false` when the desktop label already includes the formatted value. |
| `Calendar` | A checked Gregorian date within inclusive bounds. Moving between months clamps to a valid day and the allowed range. In a desktop range, both ends are checked on every draw. Moving the active endpoint past the other moves both to the new date. The selected day supplies a single keyboard tab stop for the grid. `firstDay` is 1 for Monday through 7 for Sunday. A browser supplies its own date picker. |
| `NumberField` | Preserve raw draft text while editing, including an incomplete sign or decimal point. A separate commit event reports a checked value or a parse issue. No implicit zero or rounding. |
| `CheckBox` and `Select` | Explicit flag or stable item key. Distinguish no selection from a selection of the first row. A removed selection requires a new decision. |
| `DateField` | Edit a validated calendar date with explicit display convention. Conversion to an instant requires a separate zone policy. |
| `TimePicker` | Choose a local hour and minute, with optional seconds. A step divides 60 and constrains the smallest field. The model keeps its calendar and zone policy. |
| `Enabled` and `Error` | Disable activation while preserving explanation. Associate errors with the specific keyed field. Do not rely on color alone. |
| `Live` | Announce a changed status once. Coalesce repeated identical updates. Retain the text in the view for later inspection. |
| `Focus` | Declare a target key and a distinct intent ID. Apply once after a successful update. A redraw alone cannot steal focus. |

A form binds 1 to 128 distinct control keys to direct or nested model fields. Both `std.ui.Form` and `std.ui.Wizard` check field declarations before model rules. A field with `required: true` needs nonblank text, a true flag or a nonempty vector. Surrounding whitespace stays in the draft. A text field's `length` takes an ordered pair of nonnegative integers and includes both limits. It counts grapheme clusters in the unmodified text. The first matching issue drives feedback, in required, length and model rule order. A field's `message` verb takes priority over the form’s message verb. A checklist directs an issue to its search box or first visible choice. Invalid drafts stay editable with submission disabled. For a site, attach the rules to the submission route and let the browser post its draft.

`std.ui.CommandPalette` presents a modal search over up to 4,096 commands and shows up to 16 at once. It skips disabled actions, searches labels and keywords, wraps the cursor and announces selection changes. The model stores a query and a zero-based index. `Dialog` accepts `initialFocus` for the initial control, separately from its default and dismissal commands.

Use [shared form checks](application.md#forms-and-validation) for pure feedback. A rejected submit preserves the draft and points to the first issue. Long-running saves expose progress, cancellation and an outcome. A screen must distinguish “could not confirm” from “no change.” Edits are allowed even while a previous confirmation is pending if the program explicitly tracks which draft it concerns.

`std.ui.Validated ⟨target,field,result,message,child⟩` associates the first matching issue from `std.web.form.Bind` or `std.web.form.Check` with a keyed child. The field can be a dotted path or direct field view. The message verb receives just that issue. A valid result or an unrelated field returns the original child without calling the verb. Translate the code to a user-facing message and keep the original input in the model.

```hapanta
Explain issue ← "Check " , issue.field
Edit value ← ⟨name: value⟩
Name value ←
    input ← std.ui.TextField ⟨key: "who", label: "Name", value: value, change: Edit⟩
    result ← (std.web.form.Required "name") std.web.form.Check ⟨name: value⟩
    std.ui.Validated ⟨target: "who", field: _.name, result: result, message: Explain, child: input⟩

"Only the invalid draft has an error wrapper" ⊨
    (⊃ Name "").properties.message ≡ "Check name"
    (⊃ Name "Ada").kind ≡ "textField"
```

## Large arrays, tables and charts

`std.ui.chart.Heatmap ⟨values: grid, low: 0, high: 100⟩` keeps the original
grid and clamps normalized levels to the unit interval. `BoxPlot` returns
interpolated quartiles, observed whiskers and outliers. Use
`level std.ui.chart.Contours grid` for line segments in grid coordinates.
Unbox each model before inspecting its fields. For example, pass
`⟨anchor: 1r2, zoom: 2, pan: 0⟩` to `axis std.ui.chart.Navigate event`
to halve the displayed span about the midpoint. The axis has `min`, `max`,
`low` and `high` fields. `std.ui.Chart` renders the model and a corresponding data table.
For a Cartesian series, pass the axis to `Chart` as `xAxis` or `yAxis` and to `std.ui.AxisControls` as `axis`.
The controls request a new range through `change`. Panning and zooming clip the drawing and preserve the original table.
A vector of two to eight named Cartesian series produces a shared scale and one exact table. The comparison requires the same increasing horizontal samples for every series. The 8,192-cell limit includes missing cells. Missing samples break the line and display a dash. Adjacent bar series share a baseline. Each legend name accompanies its color, and an optional cursor uses the source row index even after zooming. A desktop binding can update the cursor from a slider. Static site figures carry a snapshot of the selection. See [Present data](../guides/ui/interfaces.md#present-data).

Use `std.ui.Sparkline` for a small trend with a descriptive label and 2 to 4,096 samples.

`std.ui.Collection` searches an in-memory vector using case folding and NFC and delegates stable ordering to `std.data.table.OrderBy`. The selected projection, direction, page offset and raw query belong to the caller. For a table, optional single or multiple selection uses unique row keys across the source. Click a row or press Space on its focused row to toggle the key. Selection survives filtering and sorting. A change drops keys for records that have left the source. A page contains 1 to 1,000 rows. The last page can be shorter. The component displays an empty state and a clear action when a filter excludes all rows. See [Browse a collection](../guides/ui/interfaces.md#browse-a-collection).

`std.ui.Table ⟨rows,key,columns,selection,select⟩` takes records, an immutable row key, an ordered vector of column specifications, selected keys and an event builder. A column declares a heading and a pure value focus or formatter. `Tree` takes keyed nodes, edges, expanded keys and the corresponding selection and expansion builders. Check duplicate keys, missing parents and cycles before traversal. Sorting, filtering and expansion are explicit model changes. In a desktop table or tree with a selection, keyboard navigation starts at the first selected row in display order among the loaded rows. A sort keeps the cursor on its key while that key remains available. On Linux and macOS, the native reader receives a summary of the cursor row, with its one-based position, total row count, column headings and formatted values. The host reuses displayed cells. On Linux and macOS, Page Up and Page Down move by the number of data rows that fit, from one to ten. The active row stays in view on a resize. A summary longer than 512 UTF-8 bytes ends with an ellipsis at a grapheme boundary. Cell editing targets a key and a column, never a transient screen offset.

On desktop a `Table` has 1 to 512 columns. A column's `minimum` is 32 to 4096 logical pixels (default 88). Its `weight` is an integer from 1 to 64 (default 1). The layout reserves the greater of the scaled minimum and measured header allowance for each column. It divides spare pixels at cumulative weight boundaries. When space runs out the list scrolls horizontally. Neither measurement nor reflow reads a data row. The first column uses `start` alignment. The other columns accept `start`, `center` and `end` for headings and cells. Resizing preserves row keys and the active page.

**A million rows must not create a million controls.** Accept an array view or an explicitly paged model. Build visible rows plus a bounded overscan region. Keep selection, focus and accessibility identity by key through recycling. Expose logical row count, position and headers to assistive navigation. An unloaded page yields a request event. Discard out-of-order results by query generation. A site may use accessible paged tables to satisfy this contract.

`std.ui.Pager ⟨key,page,request⟩` provides previous and next buttons and a live status. Pass the same `page` and pure `request` verb to `Table`. The zero-based `start` is a multiple of `size` between zero and `total` inclusive. Page sizes are 1 through 65,536, totals 0 through 100,000,000. The builder receives `⟨start,size,generation⟩` for each available neighbor. It builds an event during drawing. Only activation dispatches the event. The last request is shortened to the remaining rows. Keep the original page size when updating the model. Compare generations in the update verb before displaying a reply.

```hapanta
Load page ← ⟨load: page⟩
"Page five items in batches of two" ⊨
    p ← ⟨start: 2, total: 5, size: 2, generation: 7⟩
    row ← ⊃ std.ui.Pager ⟨key: "inbox", page: p, request: Load⟩
    controls ← row.properties.children
    (⊃ controls[1]).properties.text ≡ "3–4 / 5"
    next ← ⊃ (⊃ controls[2]).properties.child
    next.properties.event.load ≡ ⟨start: 4, size: 1, generation: 7⟩
```

For `key: "inbox"` the buttons have keys `inbox.previous` and `inbox.next`. The live range uses `inbox.status`. Disabled buttons have no request to build. In `labels` override any of `previous`, `next` and `status`. The first two supply button text. The last is a verb formatting `⟨first,last,total⟩`. Each result must be nonblank text. The same fields on `Collection.labels` reach its built-in pager. Display positions start at one. With no visible rows, `first` is zero.

`std.ui.chart.Line`, `Bars` and `Scatter` accept aligned series with axis labels, units and a missing-value policy. `Histogram` takes declared strictly increasing edges, left-inclusive bins with the last upper edge included, and explicit underflow and overflow counts. Preserve input order for lines, show gaps for missing samples, and distinguish an empty series from a zero result. Validate extents and domain before drawing. `std.ui.Chart` embeds the resulting pure description with title, text summary and equivalent keyed data table. A reduced preview must identify itself and preserve access to the underlying data.

Qualify selection and editing with repeated labels, changed sort order, empty extents, right-to-left labels, very large integers and a row removed while selected. Require keyboard traversal across a virtualized boundary. Check the [grid interaction guidance](https://www.w3.org/WAI/ARIA/apg/patterns/grid/) and [keyboard interaction on Windows](https://learn.microsoft.com/en-us/windows/apps/develop/input/keyboard-interactions).

## Terminal programs

[Terminal interfaces](../guides/ui/terminal.md) use the boxed UI tree and application-owned change events. The pure entry points also work in a headless process. The terminal subset uses cell dimensions and logical text order. The terminal emulator chooses fonts, presentation and final glyph widths.

| Member | Contract |
| --- | --- |
| `Rows`, `Columns` | Accept equal-length vectors of children and signed integer sizes, up to 1,024 tracks. Allocate positive fixed tracks first. Divide the remainder by negative weights at cumulative boundaries. Zero hides a child. |
| `Paragraph` | Wrap hard lines and soft words at grapheme boundaries, then skip the optional nonnegative wrapped line offset. Cell clipping omits an indivisible cluster that would overrun the viewport. |
| `Grid`, `Window` | Keep a zero-based selection in a half-open range bounded by the viewport. Empty collections use selection zero. Format only visible rows. A table accepts a nonnegative gap and one alignment per column. Equal revisions promise equal formatted values for an index and column plan. A change to the revision or plan invalidates reuse. |
| `Start`, `Step` | A program supplies `initial`, a pure dyadic `draw` and an `update` for its events. Dimensions are positive whole numbers up to 4,096 per side and 262,144 cells in total. Invalid sizes, duplicate visible control keys, unsupported views and malformed builders fault. A transition returns a new state. Preserve the prior model and frame. A completed state absorbs further events. |
| `Snapshot`, `Diff` | One padded text per row or a batch of UTF-8 bytes for an ANSI terminal. Use the same cell widths as `std.text.width`. Preserve complete graphemes and mask password contents. A unit predecessor or resize forces a repaint. Equal displayed rows and caret produce zero bytes. With full-screen margins the renderer can use insert-line and delete-line. Set `lineMoves: false` to omit both. |
| `Decode` | Feed the prior pending byte suffix, initially empty, and up to 65,548 new bytes. Return ordered boxed events and a suffix, or `limit` for excessive input. Bound a bracketed paste to 65,536 bytes. Preserve split UTF-8 and terminal sequences. A lone Escape resolves on empty input. |
| `⎕ env Run program` | Borrow exclusive raw input with `env.terminal` and submit output to `env.stdout`. Use a scoped alternate screen. An optional `receive` request supplies at most one application event after an input batch or timeout. Restore modes on return, fault and structured cancellation. Ctrl+C or a true `done` result returns `finished` with the last model. Propagate `busy`, `unavailable`, `range`, `limit`, sink failures or `closeFailed`. Abrupt process termination can prevent cleanup. |

## Desktop programs

`std.ui.desktop.Window ⟨key,title,draw⟩` describes a window. `std.ui.desktop.Program ⟨initial,windows,update⟩` describes a model, a pure verb from model to a keyed vector of window descriptions, and a pure transition verb. A vector of windows allows independent documents, modal dialogs and a final close decision. `⎕ window std.ui.desktop.Run program` owns one serialized event queue and all child work. A handler can capture a narrowed client in the transition verb. Neither a view nor a saved model may contain that client.

[windows.hap](../../../library/packages/ui/windows/windows.hap) prepares both window models. A serial program has one `main` window with the default title `Hapanta` and an update returning a request. A desktop program returns a vector of at most 32 keyed windows. Each draw verb sees the same model snapshot. The application returns one transition for each `⟨window,event⟩` pair. The native host handles input, focus, cancellation and presenting the resulting views.

| Transition | Next observable state |
| --- | --- |
| `std.ui.desktop.Stay model` | Install the supplied model while preserving the displayed views and existing work. The next redraw uses the latest model. |
| `std.ui.desktop.Next model` | Install the new model and reconcile the views. |
| `model std.ui.desktop.Later ⟨key,work,done⟩` | Install the model, register one scoped work description and deliver its terminal reply through the pure `done` event builder. A duplicate active key is rejected. |
| `model std.ui.desktop.Cancel key` | Install the model and request cancellation of the matching work. Join it and deliver its actual terminal state. An absent key is a no-op. |

Events include the originating window key. Track a generation for every work key. A terminal event for an old search can be ignored. An old save needs reconciliation even if it can no longer replace the draft. A new stage of work can be scheduled in the completion transition. Independent work can use [structured tasks](execution.md). Never block input waiting for network I/O on the drawing thread.

A close request is an event. Allow the application to veto, ask about unsaved edits or finish pending work. Removing the last window ends admission. Cancel and join outstanding work, preserve required reconciliation records and return the final model or a host failure. On a forced process exit use saved operation identities to recover. Reopening an unrelated document under the same title cannot inherit an old completion.

`⎕ picker std.ui.desktop.PickFile spec` and `SaveFile` use native dialogs. Return a narrowed read or replacement handle, `cancelled` or a host failure. A selection does not grant access to the parent directory. `ReadClipboard` and `WriteClipboard` require the clipboard grant, a user action, an admitted media type and a byte bound. Do not fetch clipboard contents while drawing. The ordinary desktop starter needs only a window.

Supply an optional `title` of at most 256 Unicode scalars. A save request can include a single suggested `name` of 1 to 255 scalars. Separators, reserved filename characters and dot entries produce `invalid`. On Linux the chooser uses the desktop FileChooser portal over the session bus. Only an absolute local file URI is accepted. macOS uses the system open and save panels. On both platforms use the returned `file` and `path` together. The path is unit and cannot be replaced with a sibling name.

For the clipboard use `media: "text/plain"` and a UTF-8 byte limit of 1 to 1,048,576. Include `text` when writing. A successful write returns the byte count. One accepted user gesture authorizes a single desktop service request, including one made by a job started by the handler. X11 clipboard ownership normally lasts until another owner replaces the selection or the process exits.

## Server-rendered sites

A site is a compiled Hapanta service returning accessible HTML. A browser needs no Hapanta compiler, application binary, generated JavaScript or build step. Standard links and forms work with scripts disabled. The host validates the view, checks the active bindings and supplies checked drawing data and PNG bytes. The view package computes chart and calendar geometry in Hapanta. The site package escapes text and attributes, selects HTML controls and produces the same HTML and SVG for static pages and server responses.

| Operation | Contract |
| --- | --- |
| `std.web.site.Render ⟨title,view⟩` | Pure rendering of an admitted, fully bound view to an HTML response. Escape by context. Validate links, labels, language, reading order and resource references. Reject unbound actions and arbitrary raw markup. |
| `path std.web.site.Page ⟨access,draw⟩` | Build one GET route. A pure draw takes the bound input and returns a view. The `⟨access,run⟩` heading can perform a scoped read and return a page or a declared error. |
| `path std.web.site.Submit ⟨access,form,rules,run⟩` | Build a POST route with a closed form, bounded decoding, server-side validation and an authorized request builder. On success use a same-origin redirect to a fresh GET. On failure retain only safe draft fields and associated errors. |
| `std.web.site.Screen ⟨page,submissions,bindings⟩` | Validate a page and named actions as one navigable unit. Every interactive control needs a link, submission or admitted HTML behavior. Produce a route vector for `std.web.server.Run`. |

A modal dialog limits the HTML and the active bindings to its own subtree. Tabs, disclosures and native input widgets work without a script. Failed submissions reopen the section containing the rejected field and direct focus to the error. A screen uses a same-origin referrer policy for its protected forms.

A screen maps stable action keys to server-owned route descriptions. Render a form with a controlled method, explicit target, session-bound anti-forgery value and a distinct operation key where duplicate suppression is required. Never serialize a Hapanta closure, access token, trusted model or capability into the page. A form's hidden fields remain untrusted. Reload the current row and validate its revision before writing. Anti-forgery and idempotency solve different problems.

Use [context-specific output encoding](https://cheatsheetseries.owasp.org/cheatsheets/Cross_Site_Scripting_Prevention_Cheat_Sheet.html) for every interpolation. A label, a form value and a URL each have their own rules. The default renderer generates semantic landmarks, headings, labels, accessible error summaries and a usable narrow layout. A desktop-only command such as local clipboard access has no web rendering. Reject it during screen validation with a path to the control. Use explicit navigation or a server action for its web equivalent. Shared domain forms, view fragments and rules are independent of this choice.

### A protected form

The [backend starter](../../../tools/starters/templates/backend/main.hap) binds the identity provider to the gateway and serves both public and signed-in pages. To accept a form submission, bind the page and its POST handlers with `std.web.site.Screen`. Each action tag must identify one POST target. Each submitted field needs a compatible form field.

The renderer names the HTML controls. The service binds the posted data afresh. A missing field, duplicate scalar or non-integer quantity fails before the handler runs. A detailed validation response restores safe drafts by key even if `Form` declares initial values. See [field binding](../guides/ui/interfaces.md#bind-a-form) and [the gateway submission tests](../../../library/tests/hosts/gateway.hap).

Redirect after a successful write. The destination should read an authorized durable result. For retryable writes, see [transaction receipts](application.md#receipts-for-retryable-writes).

## Shipping bar

- **Native.** On a clean supported machine open a visible, resizable window with the default provider. Type with an input method, correct a validation error, navigate a large table with the keyboard, use a screen reader, change scale during editing and close during a request. Measure redraws, retained rows, responsiveness and leaked handles.
- **Web.** Launch an independent browser, disable scripts, navigate, submit valid and invalid forms, refresh, go back, repeat a submission and try an expired session. Verify escaped text, protected state changes, accessible names, error focus and behavior at high zoom. Use [WCAG 2.2](https://www.w3.org/TR/WCAG22/) as an assessment reference.
- **Shared.** Replay saved model and event traces against the pure update rules, the [library test fixtures](practice.md) and real targets. Match application events and user-visible outcomes. Pixel equality cannot certify text input, accessibility or navigation.

The split between model, rendering and updates has a precedent in [the Elm Architecture](https://guide.elm-lang.org/architecture/). The need for both toolkit and integration tests is illustrated by [Flutter's testing guide](https://docs.flutter.dev/testing/overview) and [accessibility guide](https://docs.flutter.dev/ui/accessibility). These are comparisons for qualification. [The site and desktop fixtures](../modules.md#ui) exercise the local implementation.
