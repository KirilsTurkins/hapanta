# Build a terminal interface

[Library](../../README.md) · [Guides](../README.md) · [std.tui](../../modules.md#tui) · [UI packages](../../packages.md#ui)

Use the same model, draw verb and event handlers in a terminal and a headless test. The live runner needs `terminal` for raw input and `stdout` for UTF-8 output.

For a complete working project, run `hapanta new cli first`, then `hapanta run first`. The command picker uses the same flag definitions as `hapanta run first -- --help`. Type `ver` and press Enter to run the version command, or press Escape to return to the shell.

## Run a small app

Save this example as `counter.hap`. Run `hapanta run counter.hap --grant terminal --grant stdout` in an interactive terminal. Press Enter to count, Tab to move to Exit and Enter to finish. Ctrl+C ends the session even when nothing is focused.

```hapanta
initial ← ⟨count: 0, closed: false⟩
m Update patch ← m ∪ patch
Done m ← m.closed

m Draw size ←
    title ← std.ui.Heading ⟨text: ("Count  " , std.text.Show m.count)⟩
    add ← std.ui.Button ⟨key: "add", label: "Add", event: ⟨count: m.count + 1⟩⟩
    exit ← std.ui.Button ⟨key: "exit", label: "Exit", accelerator: "Ctrl+Q", event: ⟨closed: true⟩⟩
    actions ← std.tui.Columns ⟨sizes: ¯1‿¯1, children: add‿exit⟩
    std.ui.Panel ⟨title: " Counter ", child: std.ui.Column title‿actions⟩

program ← ⟨initial: initial, draw: Draw, update: Update, done: Done, focus: "add"⟩

⎕ Main env ⇐
    result ← ⎕ env std.tui.Run program
    ¬ ("finished" ⍙ result).exists : 1
    0
```

The program owns its model. `Draw` receives the current model and a record with `columns` and `rows`. It returns one boxed view. A button supplies an event. A bound field supplies a patch from its change builder. The example uses record union as its update rule. For events such as “delete the selected row”, give `Update` a separate equation. `done` is optional and receives the new model.

The [queue monitor](../../../../library/tests/fixtures/ui/terminal.hap) adds a virtual table, a responsive details panel, a live note and pointer input. Run it from the checkout with `hapanta run library/tests/fixtures/ui/terminal.hap --grant terminal --grant stdout`. Press Ctrl+P to open the command palette. Type part of a command, choose a match with the arrow keys and press Enter. Escape closes the palette and restores focus. Ctrl+Q exits the monitor. <!-- checkout -->

At 84 columns the job list and details fit side by side. The selection marker, progress bar and shortcuts remain legible in a plain snapshot.

```text
  ORBIT   /   Queue monitor                                             ◆ Running
╭ Jobs ─────────────────────────────────────────╮ ╭ Details ───────────────────────╮
│  ID       Task                      State     │ │ Job 2                          │
│  1        Sync assets               Ready    █│ │ Generate thumbnails            │
│› 2        Generate thumbnails       Queued   ░│ │                                │
│  3        Publish report            Waiting  ░│ │ Batch ━━━━━━━───────────── 38% │
│  4        Update search             Done     ░│ │ Rate ▁▃▁▅▅▂▃▄▇▄▁▅▆█            │
│  5        Verify release            Ready    ░│ │                                │
│  6        Sync assets               Queued   ░│ │ Queue note  Check thumbnails   │
│  7        Generate thumbnails       Waiting  ░│ │                                │
│  8        Publish report            Done     ░│ │                                │
│  9        Update search             Ready    ░│ │ 1,000,000 jobs                 │
╰───────────────────────────────────────────────╯ ╰────────────────────────────────╯
Note: Check thumbnails                                       ○ Off  Pause  [ Exit ]
  ↑ ↓ Move   PgUp PgDn Page   Tab Focus   Ctrl+Q Exit           [ Ctrl+P Commands ]
```

## Test one interaction

Append these assertions and run `hapanta test counter.hap`. The assertions need no terminal or output grant.

```hapanta
"Enter activates the focused command and leaves the previous frame intact" ⊨
    start ← program std.tui.Start ⟨columns: 30, rows: 5⟩
    next ← start std.tui.Step ⟨key: "Enter"⟩
    start.model.count = 0
    next.model.count = 1
    next.focus ≡ "add"
    5 = ≢ std.tui.Snapshot next
    b"" ≡ next std.tui.Diff next
    0 < ≢ start std.tui.Diff next
    (next std.tui.Step ⟨key: "Ctrl+Q"⟩).done
```

`Start` and `Step` are also the live runner's state machine. Inspect `model`, `size`, `keys`, `focus`, `caret` and `done` on a returned state. Treat the other fields as private. `Snapshot` yields one plain string per row, padded to the viewport width. Use `std.text.width.Measure` for columns. A grapheme can occupy more than one cell.

For a custom host, send `⟨⟩ std.tui.Diff start` once. After a successful write, keep the state as the basis for the next diff. A changed size triggers a full repaint. Send a full frame again if any other writer changes the display. Setup, cleanup and input remain the custom host's responsibility.

For a one-line scroll, the renderer compares complete painted rows, including styles. When enough rows match it moves the band using ANSI delete-line and insert-line commands, then repaints the exceptions. Keep the default full-screen scrolling margins. Set `lineMoves: false` on the program for a host without these commands, or one that manages its own margins.

## Compose the screen

Coordinates start at zero. Pass positive heights or widths to reserve cells in reading order. Give a track a negative weight to split the remaining space. A zero track hides the child. For example, `1‿¯2‿¯1‿1` in `Rows` reserves a header and footer and divides the middle rows in a two-to-one ratio. Fixed tracks clip from the end on a small screen. Use the dimensions in `Draw` to replace a side panel with a single column before the layout becomes cramped.

| Need | Views |
| --- | --- |
| A label or status | `std.ui.Text`, `Heading`, `Live`, `Badge`, `Avatar`, `Divider`, `Progress` and `Sparkline` |
| Word wrapping | `std.tui.Paragraph ⟨text: message, offset: firstLine⟩` keeps hard breaks and skips the requested number of wrapped lines. The default offset is zero. |
| Stacking and grouping | `std.ui.Column` and `List` use the natural heights of their children. `Row`, `Flow` and `Split` share columns. `Panel`, `Card` and `Callout` add a border when it fits. `std.tui.Rows` and `Columns` provide exact cell tracks. |
| Input | `std.ui.Button`, `CheckBox`, `Switch`, `Select`, `RadioGroup`, `Segmented`, `Slider`, `Counter`, `Tabs`, `SearchField`, `TextField` and `TextArea` accept their usual event builders. Use `std.ui.Bind` to edit record fields. |
| Groups of controls | `Menu` stacks commands and `Toolbar` puts them side by side. `Disclosure` and `Accordion` support Enter, Space, Left to close and Right to open. Only expanded content can receive input. |
| Forms | `std.ui.Form`, `CheckList` and `TimePicker` compose the same controls. `Tiles` adapts its column count to the available width. `Error` shows a message. A disabled submit command cannot receive focus, pointer events or shortcuts. |
| Context | `std.ui.Enabled` disables a subtree. Use a root `Focus` with a new intent to request focus, or a root `Dialog` or `CommandPalette` to open a separate focus scope. |

Use a unique, nonempty text key for each interactive view. Keep the key stable across refreshes. The first visible, enabled control receives focus unless `program.focus` names another. Tab and Shift+Tab traverse controls in reading order. Closing a modal restores the prior key when available. Put essential actions where they will remain visible.

Choose terminal-compatible controls when sharing a form with a desktop application. Use the existing validation rules and change builders. For weighted rows, tiles and splits the terminal estimates eight logical pixels per column. A fixed number of cells is often easier to predict for actions at the bottom of a small screen.

Use `std.ui.Style ⟨tone: "accent", child: view⟩` for semantic colour. Override the program's `palette` entries for `normal`, `heading`, `accent`, `muted`, `edge`, `positive`, `warning`, `critical`, `focus` and `selected`. For example, `palette: ⟨focus: ⟨fg: 16, bg: 95‿215‿255, bold: true⟩⟩` uses an indexed foreground and an RGB background. Each channel and palette index runs from 0 to 255. Styles also accept `underline` and `reverse`. Set `monochrome: true` to distinguish selection and focus by video inversion. The renderer strips C0, DEL and C1 controls from cell text.

## Browse large collections

In `Draw`, construct a `std.tui.Grid` with `key`, `count`, `selected`, `row` and `change`. The indices start at zero. Use zero for an empty selection when the count is zero. The row verb receives a logical index and returns a string for a list. For a table, supply `headings` and return a vector of strings of that length. Optional `sizes` uses the column track rule. The grid reserves space for the selection marker and a scrollbar when needed.

Use `gap: 1` for one blank cell between columns and `align: "start"‿"center"‿"end"` for a left-aligned name, a centred status and a right-aligned number. Each heading uses its column's alignment. A zero track has no gap of its own. The defaults are zero space and start alignment. The same alignment names work on `std.ui.Style` for labels and paragraphs.

Up, Down, PageUp, PageDown, Home, End, click and the wheel request a new selection through `change`. Enter calls the optional `activate` builder with the selected index. The optional `empty` label replaces “No rows”. Give the grid a bounded track so the footer stays visible.

Only visible rows are formatted. For a stable data set, add a `revision` number or string. Keep it unchanged while moving the cursor and **change it whenever a formatted row could change**, including after filtering or reordering. The renderer can then reuse the overlapping rows of the previous viewport. Omit it for a live source that changes on every draw. `⟨count, selected⟩ std.tui.Window height` returns the half-open range `⟨start, stop, size⟩` for a custom list. Pass the prior `first` index to keep the view anchored.

## Handle input

Pass an optional dyadic `input` verb to the program to return a model for unhandled input. The optional `idleMs` sets the idle interval from 1 to 1000 ms, default 100. An idle notification is a timeout. Continued input can postpone it. Enable `mouse: true` for button clicks, row selection and wheel movement.

To display results from background work, set `receive` to a request that takes the current model. Have it check an application-owned queue without waiting. Return `⟨⟩` while the queue is empty or `⟨event: item⟩` for `update`. The live runner checks once after each input batch or timeout while the program is active. It draws the result together with any keyboard changes. A slow request delays the next key. For headless tests, pass the same event directly to `Step`.

| Input to `Step` | Behavior |
| --- | --- |
| `⟨key: "Left"⟩`, `⟨key: "Ctrl+P"⟩` | Navigate or invoke an enabled button accelerator. Move by grapheme with Left and Right, or by word with Ctrl+Left and Ctrl+Right. Home and End move to the limits. |
| `⟨text: "λ"⟩`, `⟨paste: "notes"⟩` | Edit the focused field. Insertions stay within 65,536 UTF-8 bytes. Paste is one edit. Password fields mask the view. The model still owns the original value. |
| `⟨click: ⟨x: 4, y: 1⟩⟩` | Place the caret, pick a visible option, set a slider to its nearest step or activate a button. A choice strip that cannot fit shows the current label between clickable arrows. Wheel events use `key: "WheelUp"` or `"WheelDown"` and an optional `point`. |
| `⟨resize: ⟨columns: 90, rows: 20⟩⟩` | Recompute layout, clipping and focus. Each extent must be between 1 and 4,096 and the viewport can have up to 262,144 cells. |
| `⟨idle: ⟨⟩⟩`, `⟨event: patch⟩` | Pass idle input to the fallback or deliver an application event directly to `update`. |

Backspace and Delete remove a grapheme. Hold Ctrl to delete by word. Ctrl+W removes the previous word. Ctrl+U and Ctrl+K delete to the start and end of the line. Ctrl+A and Ctrl+E move to those same positions. Alt+B and Alt+F move by word in terminals that send those chords.

Use the arrow keys to step a counter or slider. Click the minus or plus on a counter to request its down or up event. A bounded counter stops at both ends. A counter with independent events can implement a different policy, such as doubling a rate.

Use `std.ui.TextArea m std.ui.Bind ⟨key: "notes", label: "Notes", rows: 4⟩` for several lines. Enter adds a line even inside a dialog. Paste converts CRLF and CR to LF. Long lines scroll horizontally as you edit. Up and Down remember your column across short lines. PageUp and PageDown move by the visible editor height. Ctrl+Home and Ctrl+End jump to the beginning and end of the document. Use `readOnly: true` to allow browsing without edits.

For a VT stream, start with `b""` on the left of `Decode`. Feed each result's `pending` bytes back with the next chunk. Unbox the elements of `events` in order. A lone Escape may start a longer sequence. After 35 ms of silence, the live runner supplies an empty chunk to resolve it. Windows uses native input records. POSIX uses UTF-8, VT key sequences, bracketed paste and SGR mouse reports. A terminal can map several physical key combinations to the same bytes.

`Run` needs an interactive VT-capable terminal. It returns `finished` with the last model, `unavailable` for redirected or unavailable devices, `busy` for an input conflict, `range` for an invalid timeout, `limit` for an excessive paste or a sink or cleanup failure. Leave the output stream exclusively to the runner while it owns the alternate screen.
