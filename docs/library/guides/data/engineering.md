# Data engineering

[Library](../../README.md) · [Guides](../README.md) · [std.data](../../modules.md#data) · [Data packages](../../packages.md#data)

All the operations below work on values. The caller chooses how to read or persist bytes. Examples use known valid input. Check the returned tag before accessing a success field when handling external input.

[Tables](../../../../library/packages/data/tables) · [Scans](../../../../library/packages/data/pipeline) · [Columnar codecs](../../../../library/packages/formats/columnar)

## Rows and joins

Use record vectors with `std.data.table`. Supply `rows`, `lookup`, a left `key` and a right `by` selector. `LeftJoin`, `RightJoin` and `FullJoin` take a maximum pair count in `limit` and return `joined.left` and `joined.right` as compact masks. Each side has one flag per pair and contains only observed records in `items`. Duplicate keys produce every pair in encounter order. Full joins append unmatched right rows. `CrossJoin` takes just the two inputs and the limit and returns ordinary pairs like `InnerJoin`. A limit failure reports the required count and maximum.

```hapanta
"Keep unmatched customers" ⊨
    customers ← [⟨id: 1⟩ ⋄ ⟨id: 2⟩]
    orders ← [⟨customer: 1, cost: 8⟩]
    q ← ⟨rows: customers, lookup: orders, key: _.id, by: _.customer, limit: 10⟩
    ⟨joined: pairs⟩ ↞ std.data.table.LeftJoin q
    pairs.right.valid ≡ true‿false
    pairs.right.items.cost ≡ [8]
```

`AsOfJoin` takes column selectors and a nonnegative `tolerance` in the same units as the keys. Sort the right side by increasing time first. It returns the original left rows and one masked right column. A binary search chooses the latest observation no later than the left time, preferring the last duplicate. The tolerance is inclusive.

This follows the [backward as-of rule](https://pandas.pydata.org/docs/reference/api/pandas.merge_asof.html). The left side can be in any order. When reshaping the result, [duplicate pivot coordinates](https://pandas.pydata.org/docs/reference/api/pandas.DataFrame.pivot.html) need an explicit reduction first. Hapanta also requires a complete rectangle.

## Ordered columns

For names known only at runtime, use an ordered vector of boxed `⟨name, values⟩` records. Names must be unique and nonempty. All columns have the same height. A nullable column holds a compact [mask](../../modules.md#stdarraymask) in `values`. Position determines row alignment in the wire formats. Axis labels are local to Hapanta.

```hapanta
"Move a nullable frame between Arrow and Parquet" ⊨
    id ← ⟨name: "id", values: 1i32‿2i32‿3i32⟩
    costs ← ⟨valid: true‿false‿true, items: 8i64‿11i64⟩
    cols ← [⊂ id ⋄ ⊂ ⟨name: "cost", values: costs⟩]
    ⟨schema: schema⟩ ↞ std.data.schema.Infer cols
    ⟨bytes: stream⟩ ↞ std.formats.arrow.Encode cols
    ⟨columns: frame⟩ ↞ std.formats.arrow.Decode stream
    (schema std.data.schema.Validate frame) ≡ ⟨valid: true⟩
    options ← ⟨columns: frame, rowsPerGroup: 2, compression: "snappy", dictionary: true⟩
    ⟨bytes: file⟩ ↞ std.formats.parquet.Encode options
    (std.formats.parquet.Decode file) ≡ ⟨columns: cols⟩
```

- Pass a text vector on the left of `SelectColumns`, `Drop` or `Reorder`. Reordering requires a complete permutation. `Rename` takes `⟨from, to⟩` on the left. The result field is `columns`.
- `left std.data.table.Concat right` aligns the right side by name, checks types and nullability and appends observations. `std.data.schema.Infer` reports ordered name, kind and nullability. `Validate` checks the same contract. `defaults std.data.schema.Evolve columns` uses a target frame of the same height. It supplies missing vectors, projects away omitted fields and rejects incompatible types.
- `Unpivot` is the melt operation for nonempty dense frames. Its `long` result carries zero-based row numbers, names and boxed scalar values. `Pivot` reconstructs a complete rectangle, with names in first-seen order and no repeated coordinate.
- `Nest ⟨values, lengths⟩` groups consecutive cells, including empty groups. `Flatten` joins like vectors from one level of boxes. `Explode` also returns their zero-based parent indices.

## Nested columns

For a variable-length list, give one more offset than the number of rows. The first is zero. Each pair of consecutive offsets selects a span of child slots in `items`. An empty list and a missing list both have an empty span. Set the corresponding `valid` flag to false only for the missing list. The child can have its own validity mask or be another list. Offsets count child slots, including nulls. The leaf mask packs only the present values.

```hapanta
"Keep missing days distinct from days with no observations" ⊨
    labels ← ⟨valid: true‿false‿true, items: "rain"‿"sun"⟩
    days ← ⟨offsets: 0‿2‿2‿2‿3, valid: true‿false‿true‿true, items: labels⟩
    cols ← [⊂ ⟨name: "weather", values: days⟩]
    o ← ⟨columns: cols, dictionary: true, rowsPerBatch: 2, compression: "lz4"⟩
    ⟨bytes: data⟩ ↞ std.formats.arrow.Encode o
    ⟨view: v⟩ ↞ std.formats.arrow.View data
    v.batches.rows ≡ 2‿2
    ⟨columns: frame⟩ ↞ std.formats.arrow.Decode data
    p ← ⟨columns: frame, rowsPerGroup: 3, compression: "zstd"⟩
    ⟨bytes: file⟩ ↞ std.formats.parquet.Encode p
    (std.formats.parquet.Decode file) ≡ ⟨columns: cols⟩
```

For metadata-only access, keep the input byte vector and the result of `std.formats.arrow.View` together. Batch `b` owns `v.buffers[b.first + ⍳ b.count]` in depth-first field order. Each record gives an absolute `start` and byte `size`, including a compression prefix if present. Dictionary entries have their own buffers, id, row count and delta flag. A view checks message framing and ranges. It can succeed with a corrupt payload. Call `Decode` to validate and materialize the column values.

## Reading a range

For ORC, set `rowsPerStripe` to bound each stripe. A positive `indexStride` gives the row group length within a stripe. The default zero omits index entries. Pass the original bytes to `Decode` for a complete read. For a projection, specify `fields` in output order, a zero-based `start` and a `count`. If omitted, the count covers all remaining rows.

```hapanta
"Read two fields across a stripe boundary" ⊨
    id ← ⟨name: "id", values: 1i32‿2i32‿3i32‿4i32⟩
    region ← ⟨name: "region", values: "EU"‿"EU"‿"NA"‿"EU"⟩
    options ← ⟨columns: [⊂ id ⋄ ⊂ region], rowsPerStripe: 3, indexStride: 2, dictionary: true⟩
    ⟨bytes: data⟩ ↞ std.formats.orc.Encode options
    request ← ⟨bytes: data, start: 2, count: 2, fields: "region"‿"id"⟩
    ⟨columns: fields⟩ ↞ std.formats.orc.Decode request
    (⊃ fields[0]).values ≡ "NA"‿"EU"
    (⊃ fields[1]).values ≡ 3i32‿4i32
```

A range read skips other stripes, projects the requested streams and starts at the preceding indexed group. Without an index it starts at the beginning of that stripe. A text dictionary is loaded in full for any requested part of its stripe. This access path does not check every payload. Use a full read when validating all column data.

## Windows and scans

`std.data.window.Rank` uses one-based competition ranks. `DenseRank` leaves no gaps. Both preserve the original order. Give `Lag` and `Lead` a nonnegative shift no larger than the vector length. The result is a `masked` value. For a supplied fill use the existing time-series operations. `Rolling` takes `⟨values, width, reduce⟩` and returns one value per complete window. `Expanding` applies the reducer to every nonempty prefix.

```hapanta
"Keep leading gaps when carrying observations forward" ⊨
    ⟨masked: m⟩ ↞ 1 std.data.window.Lag 10‿11‿12
    (std.data.missing.ForwardFill m).valid ≡ false‿true‿true
    (std.data.missing.BackwardFill m).items ≡ 10‿10‿11
```

`std.data.missing.Interpolate` uses exact linear interpolation between observed measurements spaced one unit apart. Leading and trailing gaps remain missing.

`std.data.dataset.Partition` groups a record vector by first key occurrence and returns boxed `⟨key, source⟩` descriptors. You can also supply descriptors with encoded source bytes. `Scan` applies `keep` only to keys. `Next` invokes the pure loader once and returns a batch with a new cursor in `rest`, an end tag or the loader's failure. Reusing the same cursor replays that load.

`std.data.query.Plan` records the selected count without opening partitions. `Execute` runs the pure stages in order on each selected partition. Its optional `offset` defaults to zero. Offset and limit count transformed rows across partitions. A zero limit opens nothing. Skipping a prefix can still require a load because a transformation may change the row count. The limit covers output rows, so size each source partition and intermediate batch to fit in memory.

```hapanta
"Page daily charges across account partitions" ⊨
    amounts ← ⟨account: 1, fee: 4⟩‿⟨account: 2, fee: 9⟩‿⟨account: 1, fee: 6⟩
    parts ← std.data.dataset.Partition ⟨rows: amounts, key: _.account⟩
    Keep key ← key > 0
    Load batch ← ⟨rows: batch⟩
    Fees batch ← batch.fee
    stage ← std.data.pipeline.Stage ⟨name: "fees", apply: Fees⟩
    q ← ⟨parts: parts, keep: Keep, load: Load, stages: [stage], offset: 1, limit: 2⟩
    ⟨plan: plan⟩ ↞ std.data.query.Plan q
    plan.selected = 2
    (std.data.query.Execute plan).batches ≡ (⊂ [6])‿(⊂ [9])
```

### Contract evidence

The catalog groups the pure table, window, missing-data, schema, dataset, query and UUID operations at stage B. The two UUID requests need the existing stage D entropy capability. The library owners are `data/tables`, `data/pipeline` and `data/identifiers`. All results are immutable snapshots. A callback runs only during the call that invokes it. A scan retains the loader and selected descriptors. A plan also retains its stage descriptions. Neither introduces an I/O provider or extends a borrow.

| Workload | Invariant and cost to plan for |
| --- | --- |
| Group and sort | A group is emitted at the first key occurrence. Stable grades preserve input order within ties. Keys and row positions take linear space. Ordering needs a grade of the row count. Counts avoid materializing grouped rows. |
| Pair expansion | Sum the lookup multiplicities before gathering. Outer joins use at least one slot per driving row and append unmatched right rows for a full join. Bound both inputs and the pair count. Selector work and key comparisons are additional. |
| Backward time lookup | Validate right ticks in a linear pass. Each binary search keeps the first strictly greater position as its upper bound. Its predecessor is the last admissible tie, subject to tolerance. Work is linear in right rows plus logarithmic lookup per left row. |
| Dynamic frames | Schema checks scan column metadata and mask bits. Pivot groups positions once, grades disordered groups and verifies every row number from zero through height minus one. Its extra space is proportional to the input cell count. The rectangle size is checked before assembly. |
| Ranking and windows | The first position of a key in sorted order counts strictly smaller observations. Grading distinct keys first counts strictly smaller distinct values. Shifts preserve the validity axis. Width `w` gives `n − w + 1` complete windows for `1 ≤ w ≤ n`. A full-scan reducer can visit `n(n + 1)/2` elements for expanding prefixes. |
| Missing values | A prefix count indexes the preceding packed item. Reverse twice for backward fill. Exact interpolation between positions `i` and `j` weights the difference by `(x − i)/(j − i)`. One or zero observations are unchanged. Work and storage scale with mask length, with additional cost for exact arithmetic. |
| Partition scans | Pruning evaluates one flag per descriptor. Every step consumes a descriptor even if its batch is empty. The output count never exceeds the limit. Accumulation joins equally sized chunks of batch handles. Budget separately for retained descriptors, empty batches, callbacks and exact values. |

These policies can be compared with [PostgreSQL peer ranks](https://www.postgresql.org/docs/current/functions-window.html), [Arrow partition filtering](https://arrow.apache.org/docs/python/dataset.html), [Arrow field compatibility](https://arrow.apache.org/docs/python/generated/pyarrow.unify_schemas.html) and [interior interpolation](https://pandas.pydata.org/docs/reference/api/pandas.Series.interpolate.html). Hapanta requires explicit defaults for schema evolution and exact values for interpolation.

Run the [sales](../../../../library/tests/cases/data/tables.hap), [import](../../../../library/tests/cases/data/engineering.hap) and [meter billing](../../../../library/tests/cases/data/meters.hap) cases, then the [independent Go vectors](../../../../compiler/tests/app/data_contracts_test.go). Preserve group and tie order, result tags, failure precedence and the last requested partition when optimizing. <!-- checkout -->

Review the contract before changing the tie policy, mask representation or callback protocol.

## Worksheet ranges

An integer left argument selects the first worksheet and bounds expanded ZIP bytes. A record adds one-based `sheet` or its title, an inclusive `range` and an independent `cells` bound. Turn on `styles` to keep custom number formats, RGB color and fill, alignment, wrapping, bold and italic. The reader returns plain text matrices when every value is text. Otherwise each value is boxed. A blank is `⟨blank: ⟨⟩⟩`. Flags, errors, dates, clocks and date-times have separate cell types.

```hapanta
"Keep a styled heading and read just the sales totals" ⊨
    head ← ⟨text: "Total", style: ⟨bold: true, color: "FFFFFF", fill: "204060"⟩⟩
    sum ← ⟨formula: "SUM(A2:B2)", cached: 30⟩
    cells ← [⊂ "North" ⋄ ⊂ "South" ⋄ ⊂ head ⋄ ⊂ ⟨number: 12⟩ ⋄ ⊂ ⟨number: 18⟩ ⋄ ⊂ sum]
    sheet ← ⟨name: "Sales", matrix: 2‿3 ⍴ cells, freeze: 1‿0, widths: 14‿14‿20⟩
    ⟨bytes: zip⟩ ↞ std.formats.xlsx.Encode ⟨sheets: [⊂ sheet], sharedStrings: true⟩
    query ← ⟨budget: 65536, cells: 2, sheet: "Sales", range: "C1:C2", styles: true⟩
    ⟨matrix: 2‿1 ⍴ [⊂ head ⋄ ⊂ sum]⟩ ≡ query std.formats.xlsx.ReadSheetWithin zip
```

Use `⟨number: 0.5f64, style: "percent"⟩` for a percentage or a style record such as `⟨format: "#,##0.000", align: "right"⟩` for a display format. Use `⟨date: "2024-02-29"⟩`, `⟨dateTime: "2024-02-29T11:30:00"⟩` or `⟨time: "11:30:00"⟩` for civil values. Formula text excludes the leading equals sign. Ordinary strings beginning with it stay literal. Cached values are optional and can be stale.

## Wire profiles

Use the following members below `std.formats`. Unsupported formats and malformed data may produce a failure tag from an underlying reader. The bounds here describe the interoperable subsets.

| Module | Operations and boundaries |
| --- | --- |
| `arrow` | Write a little-endian V5 [IPC stream](https://arrow.apache.org/docs/format/Columnar.html). Read streams and indexed files with one or more batches. Use fixed-width signed or unsigned integers, f32, f64, flags, UTF-8, boxed byte vectors and lists. Set `dictionary` for text, `rowsPerBatch` for splitting and `compression` to `none`, `lz4` or `zstd`. The reader also handles fixed-size lists, structs, maps, replacement dictionaries in streams and dictionary deltas. Struct and map leaves become dotted names. The reader limits total rows to 16,777,216 and each compressed buffer to 256 MiB of decoded data. |
| `parquet` | `Encode` takes a frame or the options above. The defaults are one row group, PLAIN and no compression. Choose `none`, `snappy`, `gzip`, `lz4` (raw) or `zstd`. Dictionaries apply to nonempty integer and text columns. The reader checks optional CRCs, handles V1 and V2 pages, PLAIN fallback, delta encodings and byte-stream split. Repeated values become lists. Struct and map leaves become dotted paths with ancestor validity. Unannotated BYTE_ARRAY fields hold boxed bytes. TIMESTAMP_MICROS uses i64 with `logical: "timestampMicros"`. Decimal values retain their unscaled representation and scale. The reader bounds rows to 16,777,216, groups to 65,536 and uncompressed chunks to 256 MiB. |
| `flatbuffers` | `Root`, `data Field ⟨at, slot, width⟩`, `data Indirect i` and `data String i` traverse checked byte offsets. Missing fields return offset zero. Supply the schema's physical field widths. |
| `orc` | Read and write flat stripes of flags, signed integers from 8 through 64 bits, f32, f64, UTF-8 and boxed byte vectors. Use `none`, `snappy`, `zlib`, `lz4` or `zstd` compression. Optional masks use PRESENT streams. Set `dictionary` to encode text by stripe. Write DIRECT or DICTIONARY with integer RLEv1. The reader also supports RLEv2 short repeat, direct, patched base and delta. See [reading a range](#reading-a-range). |
| `npy` | Read and write numeric, Boolean, complex and nested record arrays in C or Fortran order. The reader accepts versions 1–3 and both byte orders. A record field can specify a title, byte offset or subarray shape. See [field layout](#field-layout). |
| `npz` | `Encode` packs boxed `⟨name, array⟩` entries. `budget DecodeWithin bytes` limits uncompressed NPY bytes using the [ZIP owner](../system/operations.md#stdioarchive). |
| `protobuf` | Encode numbered occurrences, messages, maps, oneofs and packed repetitions. Pass an inline schema to `Decode` or load a binary `FileDescriptorSet` with `Descriptor`. See [Protocol Buffers](../formats/interchange.md#protocol-buffers). |
| `avro` | Both `Encode` and `Decode` take an ordered schema vector on the left. Use boxed primitive fields with boolean, int, long, float, double, string or bytes. The encoding is one binary record datum without a container. |
| `msgpack` | `Encode` and `Decode` handle nil as unit, flags, exact integers, IEEE floats, text, bytes, boxed arrays and ordered maps represented by `⟨map: pairs⟩` with boxed key and value records. Nesting is bounded to 64 levels. |
| `bson` | `Encode` and `Decode` handle flat, ordered documents of boxed name and value records with unique names. Use i32, i64, f64, text, flags, unit or subtype-zero binary. |
| `ndjson` | `Parse` reads UTF-8 bytes with LF or CRLF and an optional final newline. Blank lines fail. `Write` takes boxed JSON cursors and emits one line per document. |
| `ini`, `toml` | `Parse` takes text and returns ordered settings. INI keeps repeated keys and inline punctuation. TOML supports nested tables, arrays of tables, quoted paths, multiline strings, dates, clocks and offset timestamps. Use `toml.Format` to serialize [TOML settings](../formats/interchange.md#toml-settings). |
| `netcdf` | Read and write CDF-1, CDF-2 or CDF-5 with fixed or interleaved variables, shared dimensions, scalar arrays and variable or global attributes. Use `unlimited` for the name of the record dimension. See [record variables](#record-variables). |
| `mat` | Pass `⟨name, array⟩` with an optional matching `imaginary` plane, or a boxed vector of variables for Level 4. For Level 5 or 7.3 use `⟨level: 5, matrices: vars, compression: "zlib"⟩` with compression optional. Level 5 accepts dense numeric and logical arrays of rank 2–32. Level 7.3 uses HDF5 with reversed axes, MATLAB class attributes and paired floating-point members for complex data. The reader returns `matrix` for one variable or boxed `matrices` for several. |
| `hdf5` | Read and write numeric datasets, group paths and numeric or text attributes. Storage defaults to contiguous. Choose a chunk shape and independent shuffle, zlib and Fletcher32 filters. See [grouped measurements](#grouped-measurements). |
| `xlsx` | Encode a matrix or named sheets with explicit formulas, styles, dates and shared or inline text. Read by position, title or [A1 range](#worksheet-ranges) under ZIP and cell limits. |

### Field layout

A field's `array` has the record shape followed by its optional `subshape`. The `offset` is a byte position within one record and `itemsize` is the full record width. Leave both out for a packed layout. On read they appear only for a gap or trailing padding. A field can hold another `fields` record. A `title` is a second label for that field.

```hapanta
"Keep two components together inside each Fortran record" ⊨
    id ← ⟨name: "id", array: (2‿2 ⍴ 1u8‿2u8‿3u8‿4u8)⟩
    xy ← 2‿2‿2 ⍴ (i16 ⍕ ⍳ 8).packed
    pair ← ⟨name: "xy", subshape: [2], array: xy, offset: 4⟩
    table ← ⟨fields: [⊂ id ⋄ ⊂ pair], itemsize: 12⟩
    ⟨bytes: data⟩ ↞ std.formats.npy.Encode ⟨array: table, fortran: true⟩
    (std.formats.npy.Decode data) ≡ ⟨array: table⟩
```

Use `⟨real, imaginary⟩` for two matching f32 or f64 planes. A fixed-width Unicode column uses `⟨dtype: "U6", values: words⟩` for up to six Unicode scalars per entry. Fixed byte strings, opaque bytes and half-precision floats use `⟨dtype, shape, bytes⟩` with a label such as `"S8"`, `"V3"` or `"F16"`. Bytes for half-precision values are little-endian. No object or pickle data is evaluated.

### Record variables

Supply `dimensions` in declaration order. The size of an unlimited dimension is its current length. A variable using that dimension puts it first in its own list of axes. A file can include fixed variables between record variables. The writer computes the offsets and places all fixed data before the records.

```hapanta
"Keep the current length of a NetCDF record dimension" ⊨
    time ← ⟨name: "time", size: 3⟩
    attrs ← [⊂ ⟨name: "units", value: "mm"⟩]
    rain ← ⟨name: "rain", dimensions: ["time"], array: 8i16‿5i16‿2i16, attributes: attrs⟩
    series ← ⟨version: 2, dimensions: [time], unlimited: "time", variables: [⊂ rain]⟩
    ⟨bytes: data⟩ ↞ std.formats.netcdf.Encode series
    ⟨file: result⟩ ↞ std.formats.netcdf.Decode data
    result.unlimited ≡ "time"
    result.dimensions ≡ [time]
    (⊃ result.variables[0]) ≡ rain
```

Version 1 is the default. Choose 2 for 64-bit offsets or 5 for 64-bit counts, unsigned integers and signed 64-bit data. Set `characters: true` on a u8 variable for an array of NC_CHAR octets. Attribute values are text or numeric vectors. Empty attribute lists decode to `0 ↑ [⊂ ⟨⟩]`. A single classic numeric variable without attributes that uses all fixed axes in declaration order returns `variable` and accepts the same short input. Other results use `file`. Read the [scientific contract](../../catalog/formats.md#scientific-arrays) for bounds and the [NetCDF cases](../../../../library/tests/cases/formats/netcdf.hap) for interleaving and streaming counts. <!-- checkout -->

### Grouped measurements

Use a vector of path components in `groups`. The writer creates the intermediate groups. A chunk shape has one positive extent per axis and may cut through the last row or column. The reader trims those edges and restores the logical array. Filtering without an explicit shape uses one chunk. The storage choices stay in the file.

```hapanta
"Keep a reading and its units under one station" ⊨
    grid ← 2‿3 ⍴ 3i16‿5i16‿8i16‿8i16‿5i16‿3i16
    units ← [⊂ ⟨name: "units", value: "°C"⟩]
    reading ← ⟨name: "temperature", groups: ["station"], array: grid, attributes: units⟩
    layout ← ⟨chunks: 1‿2, shuffle: true, compression: "zlib", fletcher32: true⟩
    ⟨bytes: data⟩ ↞ std.formats.hdf5.Encode reading ∪ layout
    ⟨dataset: result⟩ ↞ std.formats.hdf5.Decode data
    reading ≡ result
```

For multiple arrays, pass `⟨datasets: [⊂ first ⋄ ⊂ second], groups: [⊂ station]⟩`. A group record has a `path` and optional `attributes`. Use `0 ↑ [""]` for the root. The result is a `file` with boxed datasets and the groups that have attributes or no children. A lone dataset without those extra groups returns `dataset`. Traversal is breadth first. Indexed groups follow the stored name index, whose order can differ from insertion and display order. Select by path and name when order matters.

The [HDF5 contract](../../catalog/formats.md#scientific-arrays) lists storage and size limits. The [group and filter cases](../../../../library/tests/cases/formats/hdf5.hap) exercise empty groups, scalars, arrays, edge chunks and damaged checksums. <!-- checkout -->

[Data cases](../../../../library/tests/cases/data/engineering.hap) · [Columnar cases](../../../../library/tests/cases/formats/columnar.hap) · [Scientific cases](../../../../library/tests/cases/formats/scientific.hap) · [Serialization cases](../../../../library/tests/cases/formats/serialization.hap) <!-- checkout -->
