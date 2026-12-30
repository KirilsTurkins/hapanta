# Your first Hapanta program

[Guides](README.md) · [Build and run](../../README.md#build-and-run)

A delivery van drops boxes at three stops. Each box holds six bottles. Write an equation for one journey, check what it does on several days and print the number of bottles without changing the equation.

## Prepare a directory

With [Hapanta installed](../../tools/installer/README.md#choose-a-download), open a new terminal. Check the version and create a project directory.

```sh
hapanta --version
mkdir deliveries
cd deliveries
```

Choose a fresh directory name. Save the two files below as UTF-8. You can paste the symbols from the examples. Use a font that includes APL symbols, such as DejaVu Sans Mono. The [glyph index](../specification/30-glyphs.md) gives the Unicode number and meaning of each one.

## Write one calculation

Save this as **`route.hap`**. The first line is a comment. The second shares a verb named `Bottles` with other files in the same directory.

```hapanta
⍝ Each journey is a vector of box counts, one per stop.
Bottles boxes∷ℤ[stop] ⇐ 6 × +/@stop boxes

"Six bottles per box" ⊨
    first ← (2‿1‿3)@[stop]
    (Bottles first) ≡ 36
    (Bottles 0 ↑ first) ≡ 0

"One total for each day" ⊨
    week ← [2‿1‿3 ⋄ 1‿0‿4]@[day,stop]
    (Bottles week) ≡ (36‿30)@[day]
    (Bottles ℤ[day:7,stop:3]) ≡ ℤ[day:7]
```

```sh
hapanta check route.hap
hapanta test route.hap
```

A successful check tells you the compiler accepts the file. The test command runs the two named examples. It should report `2 passed`. Each indented body has its own local names. Change `36` in the first assertion to `35`, run the tests and locate the failed statement. Restore `36` before continuing.

## Read a phrase

The heading `Bottles boxes∷ℤ[stop]` says that one use of `Bottles` consumes a vector of exact integer counts with a named axis `stop`. It leaves the number of stops open. Read the calculation `6 × +/@stop boxes` from the right.

| Step | Expression or operation | First journey |
| --- | --- | --- |
| 1 | `boxes` supplies the labelled vector. | `(2‿1‿3)@[stop]` |
| 2 | `+/@stop` combines the counts by addition along that axis. | `2 + 1 + 3` gives `6` boxes. |
| 3 | `6 ×` multiplies the total by the number of bottles per box. | `36` bottles |

The strand mark `‿` joins the three counts. `@[stop]` names their axis. `0 ↑ first` takes zero entries while retaining the axis and integer element form. The sum of that empty vector is zero. This tests a journey with no stops.

Now inspect `week`. The stack has two rows separated by `⋄`. The axes are `day` and `stop`. The heading consumes a `stop` vector at a time, leaving `day` as the frame. The first row supplies six boxes and the second supplies five. The answer has one number for each day. There is no loop variable to manage.

## Ask about a result before collecting data

The last assertion passes a **form**. `ℤ[day:7,stop:3]` describes seven days of three counts each. It contains no observations. Applying `Bottles` to that description predicts `ℤ[day:7]`. It cannot say which day has the most deliveries. Compare the [cell rules](../specification/14-cells.md) with the [prediction rules](../specification/19-laws.md) for other examples.

Try changing the query to `ℤ[day:0,stop:3]` and the expected result to `ℤ[day:0]`. Zero days gives an empty vector of daily results. The earlier journey with zero stops gave a single zero. The position of the zero-length axis matters.

## Run a script

Save this as **`report.hap`** beside `route.hap`.

```hapanta
today ← (1‿2‿4)@[stop]
⎕ std.io.console.Print here.route.Bottles today
```

```sh
hapanta run report.hap
hapanta build report.hap
./report
```

The run and the executable each print `42`. `here.route.Bottles` selects the shared verb from `route.hap`. Importing that verb leaves its tests alone. `std.io.console.Print` constructs an output request and `⎕` performs it. In this example the whole effect is visible on the final line.

If you build again, use a fresh output name or add `--force` when you intend to replace your previous executable. For a list of the operations the program selects, run `hapanta standard --used report.hap`.

## Diagnose a change

- Replace `⇐` with `←` on `Bottles`. The tests in the same file can still see the local equation. `report.hap` loses access to it. Restore the sharing arrow.
- Rename the input axis of `today` to `depot`. The equation requires a `stop` axis. Compare the [axis labels](../specification/13-arrays.md#labelling-axes) on the input with those in the argument form.
- Replace `×` with the ASCII asterisk. Check the source location in the diagnostic and copy the multiplication symbol from the [index](../specification/30-glyphs.md#numbers-and-bases).

Return to the parent with `cd ..`. Next [trace and fix a failure](debugging.md), try [worked examples](examples.md), put the calculation behind a [package boundary](packages.md) or generate a [runnable application](starters/README.md).
