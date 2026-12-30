# Build a responsive interface

[Library](../../README.md) · [Guides](../README.md) · [std.ui](../../modules.md#ui) · [std.web](../../modules.md#web) · [Window and gateway grants](../application/host.md) · [UI packages](../../packages.md#ui)

A small window needs a record for the current state and a verb that draws it. Use `std.ui.Bind` for direct fields. Use `std.ui.App` to apply the edits, then pass the result to `std.ui.Run`. No setup code needs to create controls or connect listeners.

For keyboard-driven applications that use a console, see [Build a terminal interface](terminal.md). The terminal renderer also consumes boxed views and bound change events.

## Try the components

```powershell
hapanta new desktop Showcase
hapanta test Showcase
hapanta run Showcase
```

Choose **Customize appearance**, switch to **Jade** and turn on **Dark mode**. Press **Ctrl+B** to hide the navigation menu, then press it again to bring the menu back. Return to **Home**. In the generated workspace, [the shell](../../../../tools/starters/templates/desktop/views/shell.hap) reads the current page and [the settings view](../../../../tools/starters/templates/desktop/views/settings.hap) derives the theme from the selected palette.

[Desktop starter](../../../../tools/starters/templates/desktop/README.md) · [Interface contracts](../../catalog/interfaces.md) <!-- checkout -->

## Choose a desktop session

Use the same Hapanta source and `window` grant for every desktop. Build on the target host.

| Host | What to provide |
| --- | --- |
| Windows | An interactive Windows desktop. |
| Linux | An X11 session, including XWayland, with `DISPLAY` set. The host loads `libX11.so.6` and `libXft.so.2` and uses the installed fonts. Desktop services use `libsystemd.so.0`. A file picker needs a session bus and a desktop file chooser portal. A screen reader needs the session's accessibility bus. |
| macOS | An AppKit session on the main thread. Command works for Control shortcuts and Option for Alt shortcuts. |

For a portable application icon, use the same square RGBA pixels as for `std.ui.Image`. Pass `icon: pixels` to `std.ui.App` or `std.ui.desktop.Program`. For a square canvas image, reshape its channels with `pixels ← image.height‿image.width‿4 ⍴ image.rgba`. Keep the side between 1 and 512 pixels. The [desktop starter](../../../../tools/starters/templates/desktop/main.hap) takes its icon from a bundled [SVG resource](../../../../tools/starters/templates/desktop/resources/app-icon.svg).

The window can return `unavailable` when there is no display. Run `hapanta test` with `std.dev.test.WithWindow` to check your model on a headless machine. A normal window needs no file, clipboard or network access. Only request `picker` or `clipboard` when your application uses those desktop services.

Give each editor a stable key and a label that explains what to enter. A screen reader can follow the text and change the selection even when the field is read-only. For secrets, use `purpose: "password"` and keep the secret out of labels, help text and validation messages. Your model still owns the draft.

For right-to-left layouts, use `direction: "rtl"` on `std.ui.Theme` or on a `std.ui.Style` subtree. Keep strings in reading order. An entry such as `"שלום 42"` keeps the two digits together as you edit the surrounding text.

[Desktop services](../../catalog/interfaces.md#desktop-programs) · [Display contract and X11 text limits](../../catalog/interfaces.md) <!-- checkout -->

On Linux and macOS, use Ctrl+Z to undo typing, then Ctrl+Shift+Z or Ctrl+Y to redo it. On macOS, Command works in place of Ctrl. Double-click to select a word and triple-click to select its whole line, including text that wrapped onto another row. The line break stays outside the selection. For a password, either action selects the whole field. For a whole word, use Ctrl with an arrow, Backspace or Delete on Linux, and Option with the same keys on macOS. Command+Left and Command+Right on macOS go to the ends of the line. An explicit Option shortcut takes precedence over composing a character. Editing a different field starts a fresh local history. Use `std.ui.history` in the model for changes that should span controls, such as reordering cards or editing rows.

## Make a small window

Save the following as `timer.hap`. Run `hapanta run timer.hap --grant window` in a desktop session. The slider changes the length of a practice session. A switch updates the whole theme, and Reset changes only the duration.

```hapanta
initial ← ⟨minutes: 20, night: false⟩
Mode true ← "dark"
Mode false ← "light"

Draw m ←
    title ← std.ui.Heading ⟨level: 1, text: "Practice session"⟩
    duration ← std.ui.Slider m std.ui.Bind ⟨key: "minutes", label: "Minutes", min: 5, max: 60, step: 5⟩
    theme ← std.ui.Switch m std.ui.Bind ⟨key: "night", label: "Dark mode"⟩
    reset ← std.ui.Button ⟨key: "reset", label: "Reset", icon: "undo", event: ⟨minutes: 20⟩⟩
    actions ← std.ui.Style ⟨justify: "between", child: std.ui.Flow theme‿reset⟩
    card ← std.ui.Card ⟨children: title‿duration‿actions⟩
    std.ui.Theme ⟨mode: Mode m.night, gap: 18, radius: 16, child: card⟩

program ← std.ui.App ⟨title: "Practice", size: 460‿330, initial: initial, draw: Draw⟩
⎕ Main env ⇐ ⎕ env.window std.ui.Run program
```

Append this test and run `hapanta test timer.hap`. It replays the same three controls without a window grant.

```hapanta
⎕ Try port ←
    Send ← port.send
    longer ← ⎕ Send ⟨key: "minutes", change: 40⟩
    night ← ⎕ Send ⟨key: "night", press: ⟨⟩⟩
    reset ← ⎕ Send ⟨key: "reset", press: ⟨⟩⟩
    ⟨duration: longer.model.minutes, final: reset.model⟩

"Reset keeps the chosen theme" ⊨
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: program, run: Try⟩
    session.reply.duration = 40
    session.reply.final ≡ ⟨minutes: 20, night: true⟩
```

`App` uses a shallow record update. It replaces the fields named in each event and rejects unknown fields. Use `Bind` with a field selector to preserve the other values in a nested record. To model transitions such as checkout, pass a pure two-argument `update` to `App`. For a serialized request handler pass a program with a request-valued `update` directly to `Run`. For work in the background or multiple windows, choose `std.ui.desktop.Program`, `Later` and `Cancel`.

## Compose a screen

| Intent | Compose these views |
| --- | --- |
| Limit line length | `std.ui.Container ⟨width: 1080, padding: 16, child: body⟩` centers content inside a maximum width. |
| Group a heading, body and actions | `Card` accepts `child` or `children`, an optional `title`, `padding` and an `outline`, `raised` or `filled` variant. |
| Fit a toolbar or tag list | `Flow` measures the children and wraps them. Set `justify` on a surrounding `Style`. Use `Row` for fixed tracks and `Column` for a vertical sequence. |
| Divide the width unequally | `std.ui.Row ⟨weights: 2‿1, minimum: 220, children: editor‿summary⟩` gives the editor twice the width of the summary. When the smallest column would have less than 220 logical pixels, the row stacks. Give each of 1 to 12 children an integer weight from 1 to 64. The minimum defaults to 84 and accepts 24 to 4,096. |
| Lay out a dashboard | `Tiles ⟨minimum: 220, columns: 3, children: cards⟩` places up to three equal columns. It drops a column when the next one would be too narrow. |
| Separate navigation from content | `Shell` takes a stable `key`, labeled `items` with unique keys, a `selected` key, a `child` for the current page and optional `header` and `footer`. Supply a `change` builder on desktop or a local `target` on each link for the web. |
| Show a workflow | `Breadcrumbs` takes links and the current label. `Steps` takes `labels` and a zero-based `current` index. Use `Tabs` for peer sections and `Disclosure` for optional detail. |
| Show status | `Badge` names a state. `Metric` combines a label, value and optional detail. `Progress` shows work, `Callout` carries a title and content, and `Live` announces a changed status. |
| Help the user recover | `EmptyState` takes a title, message and optional action. `Dialog` takes a title, keyed controls and optional default and dismiss button keys. Keep the dialog in the view while it is active. |

Keys identify actions and fields across redraws. Keep each key unique across the window, including inactive panels. Use stable data identifiers when a list can be sorted. Keep drafts in the model so hiding a section cannot discard them.

## Customize a theme

Give `Theme` a record of `tokens` and a `child`. Explicit properties take precedence over the same token. `Style` scopes an override to one branch. Setting `mode` or `preset` starts a fresh color palette. A local `colors` record without a mode changes just the named colors.

```hapanta
brand ← ⟨mode: "dark", preset: "jade", accent: "#8edbc3", family: "system", fontSize: 17,
         colors: ⟨surface: "#172230", edge: "#364559"⟩, radius: 14, gap: 12⟩

Report _ ←
    title ← std.ui.Heading ⟨level: 1, text: "Playback"⟩
    icon ← std.ui.Icon ⟨name: "check", size: 24, decorative: true⟩
    status ← std.ui.Badge ⟨text: "Ready", tone: "positive"⟩
    heading ← std.ui.Flow icon‿title‿status
    plot ← std.ui.Sparkline ⟨label: "Seven days, up from 12 to 21", values: 12‿16‿15‿18‿20‿19‿21⟩
    card ← std.ui.Card ⟨children: heading‿plot⟩
    std.ui.Theme ⟨tokens: brand, child: std.ui.Container ⟨width: 720, child: card⟩⟩

"Render the same branded card without a browser" ⊨
    html ← std.web.site.Render ⟨title: "Playback", view: Report ⟨⟩⟩
    ("found" ⍙ "Ready" std.text.Find text ⊥ html.body).exists
    (std.ui.Palette brand).onAccent ≡ "#000000"
```

| Token | Choices |
| --- | --- |
| `preset` | Choose `blue` (default), `jade`, `plum` or `clay` for a complete set of coordinated colors. The default mode is light. |
| `mode`, `accent` | `light` or `dark`. Specify an optional `#RRGGBB` fill color. `Palette` derives `onAccent` and `onCritical` for filled controls, and `accentInk` for accent text against a surface. |
| `colors` | Override `canvas`, `surface`, `inset`, `ink`, `muted`, `edge`, `positive`, `warning` or `critical` with six-digit hex colors. Check contrast when overriding foregrounds and backgrounds independently. |
| `tone` and `type` | `normal`, `muted`, `accent`, `positive`, `warning`, `critical`. Type styles include `body`, `caption`, `code`, `label`, `subheading`, `heading`, `title` and `display`. Use `Heading` levels 1 through 6 for the document outline. |
| `family` and `fontSize` | `system`, `serif` or `mono` and a base size from 12 to 24. |
| `density`, `gap` and `radius` | `compact`, `regular` or `spacious`, 0 to 64 between views and 0 to 32 at corners. |
| `direction`, `align` and `justify` | `ltr` or `rtl`. Choose `start`, `center` or `end` for text and flows. A flow can also distribute space with `between`. |
| `motion` | `system` or `reduced`. |

Buttons have a `primary`, `secondary`, `quiet` or `danger` variant. Give a button or link an `icon` name beside its label. For a standalone `Icon`, choose a name from `std.ui.iconNames` or supply pixels. Provide an `alt` description, or `decorative: true` if surrounding text already conveys the meaning. An `Avatar` can use a full name to generate initials.

## Handle input

Use `m std.ui.Bind ⟨key: "name", label: "Name"⟩` when the control edits the direct field `m.name`. With `items` the binding supplies `selected`, otherwise it supplies `value`. Both include a `change` verb. A control key can also be independent of the model. For example, `m std.ui.Bind ⟨key: "where", field: _.contact.address.city, label: "City"⟩` edits just the city. The change event replaces `contact` and preserves its other fields. Use that same field view in form rules. The window and the HTML field keep the key `where`.

`TextField` accepts a `purpose` of `text`, `email`, `tel`, `url` or `password`. An editable text field accepts `suggestions: "Atrium"‿"Studio"` for a drop-down list. This still accepts free text. Use `Select` for a fixed choice. Suggestions are distinct, nonempty single lines of at most 256 UTF-8 bytes each, with up to 256 entries. Password and read-only fields reject suggestions. A browser can use `autocomplete` hints such as `username` or `new-password`. Password inputs start empty in the page, including after a rejected submission. The desktop editor masks the characters. Its model still contains the draft, so keep it out of saved state and logs. A `readOnly` editor stays selectable. Validate posted values on the server even when the displayed editor is read-only.

| Control | Model and events |
| --- | --- |
| `TextField`, `SearchField`, `TextArea` | Keep the draft as text. Use a visible label plus an optional `hint` or `placeholder`. Multiline editors accept 2 to 32 rows. |
| `NumberField` and `DateField` | Keep raw text and provide `commit` for a parsed value or `⟨invalid: draft⟩`. Bind can supply the draft and change handler when you supply the commit verb. |
| `CheckBox` and `Switch` | A boolean value and a change handler. |
| `Select`, `RadioGroup` and `Segmented` | Give each option a unique `key` and a visible `label`. The selected key flows through the change event. Use `CheckList` for a vector of keys in item order. Set `columns` from 1 to 12, inclusive selection bounds `min` and `max`, or lock specific items with `enabled: false`. |
| `Counter` | Bind an integer with `m std.ui.Bind` and set `min`, `max` and `step` as for a slider. The endpoint buttons disable automatically. To handle the two operations yourself, supply `up` and `down` events with the value and label. |
| `Slider` | Integer `min`, `max`, `step` and `value`. Defaults are 0, 100 and 1 for the range and step. Both ends and the selected value must fall on a step. |
| `Calendar` | A Gregorian `⟨year,month,day⟩` plus optional inclusive `min` and `max` records. The month grid accepts localized month and weekday vectors, a first weekday from Monday 1 through Sunday 7 and previous and next labels. Arrows move by day or week. Home and End move to the week edges. Page Up and Page Down move by month. A browser uses its date input. |
| `TimePicker` | Bind `⟨hour: 9, minute: 30⟩` or include `second`. The optional `step` divides 60 and applies to the last field. Desktop selectors replace one field at a time. Provide two or three `labels` to translate the captions. A browser submits one 24-hour value as text. Validate it on the server. |
| `ColorPicker` | Keep a six-digit `#RRGGBB` string. Give `swatches` up to 32 pairs of `label` and `color` and supply three optional channel `labels`. A desktop change from any slider or button carries a complete lowercase color. A browser submits one color input. |
| `Accordion` | Each item supplies a unique `key`, a `label` and a `content` view. Use `selected: ""` for a closed group. The change handler receives one key or the empty string. A browser uses a group of named details elements. |
| `Disclosure` | Provide `open` and `change` on desktop. A browser expands its own details element. |

To search a desktop checklist, pass `query: m std.ui.Bind ⟨key: "filter", label: "Search teams"⟩`. Give the query a separate text field in the model. The filter matches each label and its optional `keywords` with the same case folding as the command palette. `bulk: true` adds actions to select or clear all enabled matches. Hidden and locked items count toward the bounds and keep their selection. The initial selection must meet the limits. A bulk action that would exceed a limit stays disabled. Optional `labels` can replace `search`, `all`, `none`, `empty` and `reset`. Its `summary` verb takes `⟨selected, min, max, shown, total⟩` counts and returns the live status text.

On desktop, bind `Calendar` to a record such as `⟨start: firstDay, end: lastDay, active: "end"⟩` to edit a date range. Both dates must be inside any supplied bounds. The endpoint selector uses the control key plus `.edge`. It defaults to `"start"`. Moving the start past the end or the end before the start sets both to the new day. To translate the selector, supply three distinct labels such as `rangeLabels: "Edit"‿"From"‿"To"`.

Use `Enabled` with a reason when a command cannot run. Keep invalid text available for correction. `Validated` maps an issue from `std.web.form.Check` to a keyed control. Use `Focus` with a fresh intent ID when the application needs to move focus.

## Bind a form

A form builds a card from an ordered list of field declarations. Its default editor is `TextField`. Give a field an `input` verb to choose a different editor. Box declarations with different fields. The optional submit button uses the primary style and is disabled whenever a local rule fails. Set `showIssues: false` to delay displaying errors for a pristine draft.

Write `required: true` on the field for a nonblank name, a checked consent box or at least one selection. For text, add `length: 1‿48` to accept one through 48 grapheme clusters. The check leaves the original text intact. A field can supply a `message` verb receiving the issue’s `field` and `code`. If omitted, the form supplies the message. These settings work on wizard steps too. Use the form's `rules` for checks involving more than one field.

```hapanta
attendee ← ⟨guest: ⟨name: "", invited: false⟩, accepted: false⟩
details ← [
    (⊂ ⟨key: "person", field: _.guest.name, label: "Guest", required: true, length: 1‿48, autocomplete: "name"⟩) ⋄
    (⊂ ⟨key: "invite", field: _.guest.invited, label: "Send an invitation", input: std.ui.Switch⟩)
]
Editor m ←
    save ← ⟨key: "save", label: "Apply", event: ⟨accepted: true⟩⟩
    m std.ui.Form ⟨title: "Guest list", fields: details, submit: save⟩

"Only a filled-in form can be accepted" ⊨
    app ← std.ui.App ⟨initial: attendee, draw: Editor⟩
    click ← ⊂ ⟨key: "save", press: ⟨⟩⟩
    fill ← ⊂ ⟨key: "person", change: "Sam"⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: app, events: click‿fill‿click⟩
    session.reply.model.accepted
    session.reply.model.guest.name ≡ "Sam"
    1 = ≢ ⍸ session.trace.event = "disabled"
```

For a server-rendered form, bind the submit event to a `Screen` action and put the rules on `std.web.site.Submit`. A browser can only receive the initial button state until the next request. Let users submit the draft and correct errors on the returned page.

## Guide people through several steps

Give `std.ui.Wizard` the same model as a form. Its `key` identifies the zero-based current step in that model. Each step has a title and either form fields or a `draw` verb. A preview receives the current model. Other screens keep their drafts without drawing hidden controls.

```hapanta
pass ← ⟨step: 0, name: "", ink: "#2345ad", issued: false⟩
Preview m ← std.ui.Style ⟨accent: m.ink, child: std.ui.Badge ⟨text: m.name⟩⟩
Issue m ←
    person ← ⟨key: "name", label: "Name", required: true⟩
    color ← ⟨key: "ink", label: "Badge color", input: std.ui.ColorPicker⟩
    steps ← [
        (⊂ ⟨title: "Guest", focus: "name", fields: [person]⟩) ⋄
        (⊂ ⟨title: "Color", fields: [color]⟩) ⋄
        (⊂ ⟨title: "Preview", draw: Preview⟩)
    ]
    send ← ⟨key: "issue", label: "Create badge", event: ⟨issued: true⟩⟩
    m std.ui.Wizard ⟨key: "step", steps: steps, submit: send⟩

"A draft survives the return from a preview" ⊨
    app ← std.ui.App ⟨initial: pass, draw: Issue⟩
    set ← ⊂ ⟨key: "name", change: "Sam"⟩
    next ← ⊂ ⟨key: "step.next", press: ⟨⟩⟩
    back ← ⊂ ⟨key: "step.back", press: ⟨⟩⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: app, events: set‿next‿next‿back⟩
    session.reply.model.name ≡ "Sam"
    session.reply.model.step = 1
```

A desktop wizard checks the current form before advancing and stops at the first invalid earlier form when loading a saved draft. Use 2 to 32 steps. A step can set `focus` to an enabled control key. Change `labels.back` and `labels.next` to translate the navigation. Supply `change` to build a custom step event. The final action comes from `submit`. For a multi-page web form, store state on the server and bind each page to its own submission.

## Navigate with the keyboard

`std.ui.Shell` places the destinations beside the page by default. Its panes stack when the minimum widths no longer fit. If your app lets people enlarge the text, size the first pane for the longest label. The desktop starter sets `minimum: 180‿390` for the navigation pane and page. The stacked links keep that minimum after subtracting the card padding. Set `placement: "top"` to keep navigation above the page at every width.

To let desktop users hide the menu, give `navigation` a flag binding such as `m std.ui.Bind ⟨key: "expanded", accelerator: "Ctrl+B"⟩`. Start with `expanded: true` to show all destinations. The same button reopens the menu and still accepts its shortcut. Set `show` and `hide` on the binding to translate the two labels. The active heading stays visible in a badge while the menu is hidden. Give the toggle its own key, distinct from page actions. Keep a separate command palette in the header if you also want a quick way to switch pages. The [desktop starter](../../../../tools/starters/templates/desktop/views/shell.hap) labels the toggle **Collapse** or **Menu**.

Use `Dialog` with `initialFocus` to move focus to a specific field on opening. `default` and `dismiss` name enabled action keys. Escape returns focus to the previous control when it survives. A multiline editor keeps Return for inserting a line break.

`std.ui.CommandPalette` composes a desktop search dialog. Supply a `key`, a vector of `commands` and a `dismiss` event. Give each command a key, a label, an event and optional `icon`, `keywords` text or `enabled` flag. Bind the palette to a model field initialized to `⟨⟩`. The field stores the current `query` and zero-based `index`. Up and Down wrap across all matches. Enter runs the highlighted action and Escape dismisses the dialog. A command with `accelerator: "Ctrl+K"` can open it.

[Page switching](../../../../tools/starters/templates/desktop/views/shell.hap) · [Keyboard tests](../../../../library/tests/cases/ui/commands.hap) <!-- checkout -->

## Arrange a list

`std.ui.ReorderList` edits a record containing `rows` and an optional `current` key. Each of the 1 to 64 rows needs a distinct nonempty text key and a visible label. Labels may repeat. Icons are optional. Mark a row with `pinned: true` to keep it at the same position while other items move past it. Reordering carries every field of a row and keeps the selected key.

Choose a row, then use Up, Down, First or Last. Each action moves among unpinned positions. The control announces the current label and position. By default it selects the first movable row. An entirely pinned list has no active movement commands. Supply `shortcuts` for any of the four commands. To translate the control, give `labels` the keys `up`, `down`, `first`, `last`, `pinned` and an optional `position` verb that formats `⟨label,position,total⟩`.

```hapanta
stops ← [
    ⟨key: "talk", label: "Welcome", pinned: false⟩ ⋄
    ⟨key: "break", label: "Lunch", pinned: true⟩ ⋄
    ⟨key: "demo", label: "Demo", pinned: false⟩
]
agenda ← ⟨sessions: ⟨rows: stops, current: "demo"⟩⟩
Schedule m ←
    options ← ⟨key: "sessions", label: "Running order", shortcuts: ⟨up: "Alt+U"⟩⟩
    std.ui.ReorderList m std.ui.Bind options

⎕ Earlier port ←
    Send ← port.send
    moved ← ⎕ Send ⟨shortcut: "Alt+U"⟩
    moved.model.sessions.rows.label

"Move the demo before lunch while keeping lunch in place" ⊨
    app ← std.ui.App ⟨initial: agenda, draw: Schedule⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: app, run: Earlier⟩
    session.reply ≡ "Demo"‿"Lunch"‿"Welcome"
```

For cancellable changes, bind to a draft inside a `Dialog` and copy the draft into the saved model only on confirmation.

## Browse a collection

`std.ui.Collection` handles local filtering, sorting and pagination. Bind its state to a field initialized to `⟨⟩`. Its `search` verb supplies text per record. Matching trims the query, folds case and normalizes to NFC. Each order has a unique key, a label and a `by` projection. Supply a `draw` verb over the current rows, for example to build a table or a set of cards.

```hapanta
books ← ⟨title: "Waves", year: 2020⟩‿⟨title: "Tracks", year: 2018⟩
orders ← ⟨key: "title", label: "Title", by: _.title⟩‿⟨key: "year", label: "Year", by: _.year⟩
Shelf m ←
    Names rows ← std.ui.List std.ui.Text¨ rows.title
    std.ui.Collection m std.ui.Bind ⟨key: "shelf", rows: books, size: 8, search: _.title, orders: orders, draw: Names⟩

"Filtering a collection resets its page" ⊨
    app ← std.ui.App ⟨initial: ⟨shelf: ⟨⟩⟩, draw: Shelf⟩
    event ← ⟨key: "shelf_query", change: "wave"⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: app, events: [event]⟩
    session.reply.model.shelf.start = 0
    "Waves" ∊ session.reply.windows[0].nodes.label
    ¬ "Tracks" ∊ session.reply.windows[0].nodes.label
```

To display a table directly, supply `table` in place of `draw`. Use `selectionMode: "single"` or `"multiple"` for a desktop selection. The default `"none"` displays rows without a selection action. Give the table a stable `key` field, which defaults to `"id"`. Its control id defaults to the collection key followed by `.table`. The collection supplies the rows, page and selection. Choosing the same row twice clears it. Multiple selection adds **Select page**, which keeps picks from other pages. **Clear selection** also clears filtered-out rows. The next change discards keys removed from the source. Customize `labels.selectPage`, `labels.clearSelection` and a `labels.selected` verb that accepts the number selected.

When a desktop table opens with selected rows, the first loaded selection in display order is the starting point for the arrow keys. If you sort a list while using the keyboard, the cursor follows the same key. For example, with Tuesday selected in a Monday to Friday list, Down selects Wednesday. Reverse that list and Down now selects Tuesday. On Linux and macOS, Page Up and Page Down move by the number of data rows that fit, up to ten. A screen reader can also read the current row’s position, headings and values. With `std.dev.test.WithWindow`, send `⟨key: "orders", row: 12⟩` to inspect the thirteenth row. Its `caption` might read “13 / 16 · Order 113”.

Filter the same collection by several categories with `facets`. For instance, add `facets: [⟨key: "year", label: "Year", by: Year, all: "Any year"⟩]` to the shelf above and define `Year book ← std.text.Show book.year`. A category projection returns nonempty text. Up to 12 filters can each show 127 distinct choices including a saved category. Choices come from the complete source. A filter keeps its meaning when a second filter or an edit hides the last matching item.

The bound `facets` record stores the chosen text by key. An absent value or `""` allows every category. Matching is exact within each category. Changing a filter goes back to the first page. **Clear filters** clears the text and categories together and retains sort and selection. Customize `labels.reset` and supply a `labels.matches` verb to format the result count. For a window test, send `⟨key: "shelf.filter.year", change: "=2020"⟩` to choose 2020 or `change: "all"` to remove just that filter.

Use these options to complete selected tasks as one undoable edit. Set `columns` to restrict the fields shown. Use unique keys across the full source, including hidden rows. A selectable collection adds a `selection` vector to the bound state after the first change.

The collection returns complete `query`, `order`, `descending` and `start` state on each change. Page size ranges from 1 to 1,000. The component sorts the matching rows in memory. For larger sources, use `std.ui.Table` and `std.ui.Pager` with an explicit data page and a request verb.

To change paging text, pass `labels` to the collection or pager. Set `previous` or `next` for the buttons. Set `status` to a verb that takes `⟨first,last,total⟩` and returns the spoken and visible range. A task list might display “Tasks 1–4 of 6”. Omitted labels keep their defaults.

### Undo and redo edits

Start with `edits ← std.ui.history.Start ⟨value: rows, limit: 32⟩`. Render `edits.value`. On Save, use `edits std.ui.history.Record updated` as the new history. Put each completed operation in the history once. Keep the draft, current selection, search query and next unused ID outside it. This lets people undo a deletion without losing their current filter.

Bind the buttons' `enabled` properties to `edits.canUndo` and `edits.canRedo`. Use `std.ui.history.Undo edits` and `std.ui.history.Redo edits` to move through saved values. The default limit is 64 edits. Choose 1 to 1,024 to suit the size of the snapshots. A changed value clears redo. A matching value or a step past either end leaves the history unchanged. Snapshots can retain previous content, so exclude passwords and discard the history when closing a document.

[Record and form tests](../../../../library/tests/cases/ui/composition.hap) <!-- checkout -->

## Present data

Use `std.ui.Metric` for one labelled value. Supply an optional `icon` name, a `format` verb returning text, a `detail` badge with a semantic `tone`, a card `variant` and `padding`. A `trend` uses the same labelled sample description as `Sparkline`. For instance, `trend: ⟨label: "Visits rose over three weeks", values: 19‿24‿27, height: 48⟩` adds a small line below the value. Describe the data in the label so it makes sense without seeing the line.

For a vector of small records with a unique `id`, use `std.ui.Table ⟨rows: records, title: "Guests"⟩`. The headings come from the record fields. **This displays every field.** For a public page, supply `columns` explicitly to choose what visitors see. Give each column a `heading` and a `value` field selector or a pure `format` verb. Use `key` when another field identifies the row.

For a desktop table, give long text more space with `⟨heading: "Task", value: _.title, minimum: 238, weight: 5⟩`. Try `⟨heading: "Cost", value: _.cost, align: "end"⟩` for a numeric column after the first. Each of the 1 to 512 columns starts with its `minimum` (32 to 4096 logical pixels, default 88) and enough space for its heading up to 420 logical pixels. The remaining width follows each column’s `weight` (1 to 64, default 1). A narrow window scrolls horizontally. The first column uses `start`. Subsequent columns also accept `center` and `end`. The same settings work in a collection’s `table.columns`.

A `Tree` takes nodes with `key` and `label`, plus optional edges with `parent` and `child` keys. The roots follow node order and siblings follow edge order. Use `expanded` and `selection` for initial state. On desktop, `expand` and `select` event builders let the app update this state. On a site, omit the event builders. The page renders nested disclosures with a limit of 1,000 nodes and 64 levels. Even closed branches can reach the browser. Filter private rows on the server first.

Use `std.ui.chart.Line`, `Bars`, `Scatter` or `Histogram` for Cartesian data. `std.ui.Chart` takes the series, a title and a summary. For a zoomable view, keep a record of `min`, `max`, `low` and `high` in the model. Give the same record to `Chart` as `xAxis` or `yAxis` and to `AxisControls` as `axis`. Its `change` handler receives a new range. The original rows stay available as a table. Exact fractional limits appear as short decimals or fractions. To show units, add a pure `format` verb to the axis. It receives each exact endpoint. Keep labels short enough for the chart margin. Labels over 12 Unicode scalars are omitted.

For a comparison, pass a vector of two to eight named `Line`, `Bars` or `Scatter` series. They share a strictly increasing horizontal vector. Use at least two rows and at most 8,192 cells across the series. A `valid` mask excludes missing values from scale calculation, breaks lines and writes a dash in the matching table cell. Each series can override its `color` with a six-digit RGB value. Choose colors for the background you use. Give each series a distinct name so readers can compare the numbers without relying on color.

By default several bar series sit side by side. With `stacked: true` two or more bar series share one horizontal slot per sample. Positive bars add upward and negative bars add downward from zero. A missing value leaves the other contributions unchanged. Lines and scatter points can share the same scale.

Set `visibility: ⟨value: true‿false‿true⟩` to show the first and third series. For clickable legend switches, start with one flag per series in the model and pass `visibility: m std.ui.Bind ⟨key: "shown"⟩`. At least one series stays visible. Its switch is disabled until you show another. Hiding a series recalculates the automatic scale and bar positions, and retains every column in the source table. Use explicit axes to keep a fixed scale. In a comparison, bars at a source endpoint have space for their full width. A visible cursor highlights the inspected bar and crosses the stack beneath any sample points. Panning away hides the highlight without dropping the inspected row.

A single line, scatter or bar series can also use the comparison cursor. Supply increasing x values and a name, or let the vertical label name the series. For a fixed inspection point set `cursor: ⟨value: 2⟩` to inspect the third source row. On desktop, set `cursor: m std.ui.Bind ⟨key: "sample"⟩` with `sample` initialized to a zero-based row index. Move the slider with the keyboard to read all series at that point. A zoom hides the marker when the selected point leaves the viewport. It preserves the selection and table.

For two-dimensional grids, pass `std.ui.chart.Heatmap` or `level std.ui.chart.Contours grid` to `Chart`. Use `BoxPlot` to show quartiles and outliers. For a small inline trend, `Sparkline` takes 2 to 4,096 samples. Supply a label describing the trend.

## Share a page with the browser

The [backend starter](../../../../tools/starters/templates/backend/main.hap) defines two pages alongside its API. The public `/login` page redirects to the development sign-in form. The signed-in `/` page redirects to the API description. To display your own page, return a view from its drawing verb. Share the data and presentation with the desktop view and give each host its own event handling.

Use `std.web.site.Render` for a static response. For actions, `std.web.site.Screen` binds a page and named submissions to routes. Bind every submitted field to the server form and every submit button to a route. Checkbox groups use one field per option, named `prefix_item`. A browser handles local tabs and disclosures. The server validates input and supplies the next view. Desktop event builders stay in Hapanta.

[Browser tests](../../../../library/tests/cases/ui/site-controls.hap) <!-- checkout -->
