# Formats, command lines and configuration

[Library](../README.md) · [Catalog](README.md) · [Format modules](../modules.md#formats) · [Text and bytes](values.md) · [I/O](execution.md)

These contracts cover value transformations. File and network providers transfer the bytes. Applications choose the schema, limits, trust policy and migrations. Decoders do not evaluate input as source, open referenced resources or perform requests.

For examples, choose the guide that matches the representation.

- [Publishing and markup](../guides/formats/publishing.md) describes document writers, archive budgets and HTML selectors.
- [Configuration and wire records](../guides/formats/interchange.md#check-external-configuration) describes JSON variants, literal settings and bounded binary records.
- [Thrift and Cap’n Proto](../guides/messaging/rpc.md) covers nested binary and compact structs, pointer trees, packed words and RPC envelopes.
- [Data interchange](../guides/formats/interchange.md) covers records, documents, binary arrays and geographic data.
- [Data engineering](../guides/data/engineering.md#wire-profiles) compares supported columnar, scientific and record formats.
- [Contacts and synchronization](../guides/formats/contacts.md) covers vCard, JSContact and calendar documents. [Date and time](../guides/time/calendars.md) covers timestamps and zones.
- [Sensor measurements](../guides/network/iot.md) covers SenML and concise problem details.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| web.dom.operations | formats/markup | B | formats.xml.query formats.xml.document | pure | At Replace |
| contacts.vcard.wire | formats/organizer/cards | D | calendar.icalendar.wire text.unicode text.units text.fields text.join | pure | Parse Format ParseAll FormatAll Values Components |
| contacts.jcard.wire | formats/organizer/json | D | contacts.vcard.wire formats.json.interchange | pure | Parse Write |
| contacts.xcard.wire | formats/organizer/xml | D | contacts.vcard.wire formats.xml.query formats.xml.write | pure | Parse Write |
| contacts.jscontact.wire | formats/organizer/contacts | D | contacts.vcard.wire formats.json.interchange time.timestamp.wire calendar.wire text.show | pure | Parse Write FromVCard ToVCard |
| calendar.jcal.wire | formats/organizer/json | D | contacts.vcard.wire formats.json.interchange | pure | Parse Write |
| calendar.xcal.wire | formats/organizer/xml | D | contacts.vcard.wire formats.xml.query formats.xml.write | pure | Parse Write |
| geo.json.document | formats/geo | B | formats.json.interchange | pure | Parse Valid Write |
| geo.sequence.stream | formats/geo | B | geo.json.document formats.json.interchange | pure | Parse Read Write |
| geo.uri.location | formats/geo | B | geo.json.document formats.json.document text.fields text.join text.show | pure | Parse Format Equivalent Point FromPoint |
| calendar.jscalendar.wire | formats/organizer/scheduling | D | formats.json.interchange time.timestamp.wire text.fields | pure | Parse Write |
| formats.json.write | formats/json | B | text.show text.units math.number.convert | pure | Encode |
| formats.json.null | formats/json | B | - | pure | null |
| formats.flatbuffers.table | formats/columnar | B | text.units bytes.fixed | pure | Root Field Indirect String |
| formats.arrow.stream | formats/columnar | B | formats.flatbuffers.table array.mask.values bytes.fixed math.number.convert text.units compress.zstd.codec compress.lz4.frame | pure | Encode Decode View |
| formats.parquet.pages | formats/columnar | B | bytes.hash.operations bytes.fixed math.number.convert text.units compress.snappy.block compress.lz4.block compress.gzip.codec compress.zstd.codec | pure | Encode Decode |
| formats.protobuf.fields | formats/serialization | B | bytes.fixed text.units | pure | Encode Decode |
| formats.protobuf.descriptors | formats/serialization | B | formats.protobuf.fields text.search text.units | pure | Descriptor |
| formats.avro.record | formats/serialization | B | bytes.fixed text.units | pure | Encode Decode |
| formats.msgpack.values | formats/serialization | B | text.units | pure | Encode Decode |
| formats.bson.document | formats/serialization | B | text.units | pure | Encode Decode |
| formats.orc.stripe | formats/columnar | B | formats.protobuf.fields bytes.fixed math.number.convert text.units compress.deflate.codec compress.snappy.block compress.lz4.block compress.zstd.codec | pure | Encode Decode |
| formats.npy.array | formats/scientific | B | bytes.fixed math.number.parse text.show text.join text.units | pure | Encode Decode |
| formats.npz.archive | data/archives | B | formats.npy.array io.archive.zip text.fields text.edges | pure | Encode DecodeWithin |
| formats.safetensors.write | formats/safetensors | B | bytes.fixed formats.json.write | pure | Encode |
| formats.safetensors.read | formats/safetensors | B | bytes.fixed formats.json.document | pure | Decode |
| formats.gguf.weights | formats/gguf | B | bytes.fixed text.units | pure | Encode Decode |
| formats.onnx.graph | formats/onnx | B | bytes.fixed formats.protobuf.fields | pure | Encode Decode |
| formats.netcdf.classic | formats/scientific | B | bytes.fixed text.units text.unicode | pure | Encode Decode |
| formats.mat.matrix | formats/scientific | B | bytes.fixed text.units compress.zlib.codec formats.hdf5.dataset | pure | Encode Decode |
| formats.hdf5.dataset | formats/scientific | B | bytes.fixed text.units compress.zlib.codec | pure | Encode Decode |
| formats.sbe.document | formats/serialization | B | bytes.fixed | pure | Encode Decode |
| formats.capnp.document | formats/serialization | B | bytes.fixed text.units | pure | Encode Decode Read Text AsText Pack Unpack |
| formats.thrift.document | formats/serialization | B | bytes.fixed | pure | Encode Decode EncodeCompact DecodeCompact |
| formats.asn1.document | formats/asn1 | B | text.units text.join text.show | pure | Encode Decode |
| formats.json5.syntax | formats/json | B | formats.json.interchange | pure | Parse |
| formats.jsonc.syntax | formats/json | B | formats.json.interchange | pure | Parse |
| formats.jsonschema.syntax | formats/json | B | formats.json.interchange | pure | Validate |
| formats.dotenv.syntax | formats/properties | B | formats.json.read text.fields text.words text.units text.edges | pure | Parse |
| formats.hcl.syntax | formats/properties | B | formats.json.interchange text.fields text.words text.units text.edges | pure | Parse |
| formats.odt.document | data/archives | B | io.archive.zip formats.xml.write formats.xml.query text.units | pure | Encode DecodeWithin |
| formats.ods.document | data/archives | B | io.archive.zip formats.xml.write formats.xml.query text.units text.show | pure | Encode DecodeWithin |
| formats.odp.document | data/archives | B | io.archive.zip formats.xml.write formats.xml.query text.units text.show text.join | pure | Encode DecodeWithin |
| formats.docx.document | data/archives | B | io.archive.zip formats.xml.write formats.xml.query text.units text.join | pure | Encode DecodeWithin |
| formats.epub.document | data/archives | B | io.archive.zip formats.xml.write formats.xml.query text.units time.wire | pure | Encode DecodeWithin |
| formats.pptx.document | data/archives | B | io.archive.zip formats.xml.write formats.xml.query text.units text.join text.show text.fields | pure | Encode DecodeWithin |
| formats.pdf.document | formats/publishing | B | text.units text.edges text.join text.utf16.codec bytes.fixed bytes.base math.number.convert array.edges text.format.display compress.zlib.codec | pure | Encode |
| formats.rtf.document | formats/publishing | B | text.units text.show text.join math.number.convert text.utf16.codec | pure | Encode Decode |
| formats.latex.syntax | formats/publishing | B | text.units text.join | pure | Write |
| formats.plist.syntax | formats/xml | D | formats.xml.read text.fields text.words | pure | Decode |
| formats.ion.syntax | formats/literals | B | formats.json.read text.units | pure | Parse |
| formats.edn.syntax | formats/literals | B | formats.json.read text.units | pure | Parse |
| text.markup.operations | formats/markup | D | formats.html.syntax formats.xml.write formats.xml.query text.join | pure | Escape Sanitize |
| formats.html.syntax | formats/markup | D | formats.xml.query formats.xml.write text.fields text.case text.words text.join text.search text.edges text.units | pure | Parse Write Element |
| formats.css.syntax | formats/markup | D | formats.xml.query text.units text.fields text.words text.search text.case | pure | Parse Select |
| formats.markdown.blocks | formats/markup | B | formats.xml.write text.fields text.words text.search text.join text.edges text.units text.show text.unicode | pure | Render |
| formats.markdown.tree | formats/markup | D | text.fields text.case text.unicode text.repeat text.words text.search text.join text.edges text.units text.show text.iregexp.pattern | pure | Parse Inline Write Headings Links Slug |
| formats.xlsx.workbook | data/archives | D | io.archive.zip formats.xml.write formats.xml.query formats.json.read formats.json.write calendar.wire calendar.days time.wire time.unix text.unicode text.units text.show text.join text.search | pure | Encode ReadSheetWithin |
| formats.ndjson.lines | formats/json | B | formats.json.interchange formats.json.document | pure | Parse Write |
| formats.ini.settings | formats/properties | B | text.fields text.words text.edges text.units | pure | Parse |
| formats.toml.settings | formats/properties | D | formats.json.read formats.json.write calendar.date calendar.wire math.number.float text.search text.show text.units | pure | Parse Format |
| formats.json.read | formats/json | B | text.units math.number.convert math.number.parse | pure | Decode |
| formats.json.limited | formats/json | B | formats.json.read | pure | DecodeWithin |
| formats.json.canonical | formats/json | B | formats.json.limited formats.json.write | pure | DecodeCanonicalWithin |
| formats.json.projection | formats/json | B | formats.json.limited | pure | ProjectWithin |
| formats.json.document | formats/json | B | formats.json.limited | pure | ParseWithin Kind Raw At Entries Elements As |
| formats.json.unpack | formats/json | B | formats.json.document formats.json.null | pure | Unpack |
| formats.json.interchange | formats/json | B | formats.json.document formats.json.write text.fields text.join text.search text.show math.number.parse math.number.round | pure | Parse Pointer Fragment Patch MergePatch Path Canonicalize ParseSequence WriteSequence |
| cbor.problem.details | network/coap/problem | D | cbor.codec uri.reference text.locale.parse | pure | Encode Decode |
| formats.senml.measurements | formats/senml | B | math.number.convert math.number.float text.units | pure | Resolve Features Columns Pack |
| formats.senml.json | formats/senml | B | formats.senml.measurements formats.json.document formats.json.write formats.json.interchange bytes.url math.number.parse text.fields text.join | pure | Json ParseJson |
| formats.senml.cbor | formats/senml | B | formats.senml.measurements cbor.codec text.fields text.show | pure | Cbor ParseCbor |
| formats.senml.xml | formats/senml | B | formats.senml.measurements formats.xml.document formats.xml.query formats.xml.write formats.json.write bytes.url math.number.parse text.fields | pure | Xml ParseXml |
| cbor.codec | formats/cbor/codec | B | text.units math.number.convert | pure | Parse ParseWithin Kind Raw Value Elements Entries Encode Write ParseSequence WriteSequence |
| cbor.array.typed | formats/cbor/tags | B | cbor.codec bytes.fixed | pure | Encode EncodeWith Decode Write |
| cbor.date.dates | formats/cbor/tags | D | cbor.codec calendar.wire calendar.days | pure | Encode Text Decode |
| cbor.time.clock | formats/cbor/tags | D | cbor.codec time.scale time.timestamp.wire math.number.float | pure | Encode Duration Period Decode Write |
| cbor.ip.address | formats/cbor/tags | B | cbor.codec | pure | Encode Decode |
| cbor.oid.arcs | formats/cbor/tags | B | cbor.codec | pure | Encode Relative Enterprise Decode |
| cbor.storage.files | formats/cbor/tags | B | cbor.codec | pure | Wrap Label Envelope Decode ContentTag ContentFormat |
| formats.xdr.codec | formats/xdr | B | math.number.convert text.units | pure | Encode Decode Read |
| text.regex.grammar | text/patterns | B | math.number.convert text.units | pure | Compile |
| text.regex.captures | text/patterns | B | text.regex.grammar text.units math.number.convert | pure | Match Search |
| text.regex.edit | text/patterns | B | text.regex.captures text.join text.units math.number.convert | pure | Replace Split |
| text.iregexp.pattern | text/patterns | B | math.number.convert text.units | pure | Valid Match Search |
| cbor.cddl.schemas | formats/cbor/schema | B | cbor.codec formats.json.read formats.json.write math.number.parse bytes.base text.search | pure | Parse Validate ValidateWith |
| formats.xml.document | formats/xml | B | text.units text.search math.number.convert | pure | Parse ParseWithin |
| formats.xml.query | formats/xml | B | formats.xml.document text.join | pure | Document Kind Name Position Raw Text Attributes Attribute Namespaces Children Elements Select Descendants |
| formats.xml.write | formats/xml | B | formats.xml.document text.fields text.join | pure | Chars CData Comment Instruction Element Write |
| formats.xml.encode | formats/xml | D | formats.xml.write text.show calendar.wire | pure | Encode |
| formats.xml.read | formats/xml | D | formats.xml.query math.number.parse calendar.wire | pure | Decode DecodeWithin As |
| formats.yaml.document | formats/yaml | B | formats.json.document formats.json.write text.units text.search math.number.convert | pure | Parse ParseWithin |
| formats.yaml.read | formats/yaml | B | formats.yaml.document | pure | Decode DecodeWithin |
| formats.yaml.write | formats/yaml | B | formats.yaml.document text.join | pure | Write Encode |
| formats.yaml.stream | formats/yaml | B | formats.yaml.document formats.json.interchange text.fields text.words text.unicode | pure | MediaType ParseStream Fragment |
| formats.csv.records | formats/csv | B | text.units text.join text.search | pure | Parse Write |
| formats.csv.incremental | formats/csv | D | formats.csv.records | pure | Start Feed Finish |
| formats.csv.typed | formats/csv | D | formats.csv.records calendar.wire math.number.parse text.show | pure | Records Decode Encode |
| formats.csv.batches | formats/csv | D | formats.csv.incremental formats.csv.typed | pure | StartRecords |
| formats.csv.fragments | formats/csv | B | formats.csv.records text.fields | pure | ParseStrict Fragment |
| uri.reference | network/uri | B | text.units text.join text.search net.address | pure | Parse Render Resolve |
| uri.parts | network/uri | B | math.number.convert text.units | pure | Escape Unescape |
| uri.form | network/uri | D | uri.parts text.fields text.join text.search | pure | ParseForm FormatForm |
| uri.fields | network/uri | D | uri.form uri.parts text.fields text.join text.search | pure | ParseQuery FormatQuery |
| app.cli.options | application/startup | B | text.join text.search | pure | Parse Usage |
| app.cli.version | application/startup | D | text.units text.words | pure | Version |
| app.cli.commands | application/startup | D | app.cli.options | pure | Command Group |
| app.cli.run | application/startup | D | app.cli.commands | scope | Run |
| app.config.layers | application/startup | D | collections.map.index text.search | pure | Merge Validate |
| text.template.render | text/formatting | B | text.units text.words text.fields text.search text.join | pure | Render |
| text.format.display | text/formatting | B | text.join math.number.round text.units text.search text.show text.repeat | pure | Integer Decimal Template |

## Columnar exchange

The [columnar codecs](../guides/data/engineering.md#nested-columns) take ordered, uniquely named columns of equal height. Arrow and Parquet share a compact nullable leaf and up to 15 list levels. Every list starts at offset zero, has nondecreasing offsets and ends at the child length. Missing lists have zero length. Struct fields are projected to dotted names. A null ancestor makes its child null. Map entries project to aligned lists. Projection preserves the values and loses the distinction between an absent struct and a present struct with all fields null. Writers emit the projected fields as named columns.

`formats.arrow.stream` checks message, file block and buffer ranges before payload access. A view returns offsets into the caller's original bytes without inflating, copying or interpreting body buffers. Metadata and range descriptors require space. Materialization validates node lengths, null counts, dictionary indices and offsets. The writer emits V5 streams. The reader handles V5 streams and files with up to 65,536 batch messages including dictionaries, 16,777,216 rows and 256 MiB per inflated buffer.

`formats.parquet.pages` checks page and chunk sizes, optional page checksums and row counts. Repetition and definition levels carry through page boundaries. The reader reconstructs list spans per group and rebases them when joining groups. Budget for decoded pages, level vectors, dictionary values and the requested output. Compressed byte counts alone do not bound the memory needed for values. Page encoding and logical annotations follow the [Parquet format](https://parquet.apache.org/docs/file-format/data-pages/encodings/). Unsupported types, paths that collide after projection and inconsistent levels fail.

`formats.orc.stripe` uses a flat STRUCT root. Byte, signed integer, float, boolean, string and binary columns can carry independent PRESENT streams. Each stripe resets its dictionary and compression streams. Bound the total row count to 16,777,216, stripes and index entries per stripe to 65,536 each and an inflated stream to 256 MiB. A range request checks the stripe directory and the selected fields’ row positions. Only selected payloads are interpreted. A malformed omitted stream may remain undetected. A full decode checks exact run lengths. See the [ORC format](https://orc.apache.org/specification/ORCv1/) and [indexed read example](../guides/data/engineering.md#reading-a-range).

## Protocol Buffers

`formats.protobuf.fields` preserves the encounter order of occurrences in a boxed vector. Inline schemas reject unknown fields and keep repetitions unless singularity or a oneof is specified. Declaring a repeated numeric field permits [both packed and unpacked wire segments](https://protobuf.dev/programming-guides/encoding/). The schema-aware writer packs adjacent repetitions when requested. Map keys are integral, Boolean or text. The last entry for a key replaces earlier entries. Singular submessages merge field by field. The reader checks required fields after combining fragments. An invalid known field or truncated unknown field fails even when a later value would replace it.

`formats.protobuf.descriptors` accepts a binary [FileDescriptorSet](https://protobuf.dev/programming-guides/techniques/#self-description) containing referenced message and enum definitions. Use absolute type references as produced by the schema compiler. An imported graph omits validated unknown fields from decoded output, uses the declared labels and resolves wire numbers for enums. Decoding does not materialize absent defaults except inside a map entry. Edition-specific features, groups, extension interpretation, nonminimal varints, source parsing, code generation and preservation of unknown bytes are excluded. This reader checks the supported wire declarations. It does not replace a schema compiler.

Limit each set to 16 MiB, 1,024 files, 4,096 named types and 65,536 wire occurrences per descriptor record. The declaration and payload depth bounds are 32. Map entries accept up to 64 occurrences in descriptor mode. See the [schema examples](../guides/formats/interchange.md#protocol-buffers).

## TOML settings

`formats.toml.settings` reads [TOML 1.1](https://toml.io/en/v1.1.0) into ordered rows. Reject duplicate keys, conflicting table definitions and attempts to extend an inline table. Group array elements under their first declaration and associate later subheaders with the most recent element. Key identity is case-sensitive. Each path may have up to 128 components. Count each array or inline table as one of up to 32 containers. Each array-of-tables header contributes two containers, the array and its element.

The writer emits equivalent dotted assignments and inline values, then verifies them against the same parser. Formatting keeps the typed data, including signed binary64 zero and explicit offsets. It omits comments, original whitespace and the choice of quote, number base or bracket syntax. See [settings and time values](../guides/formats/interchange.md#toml-settings).

## Excel workbooks

`formats.xlsx.workbook` uses in-memory OPC parts. Select worksheets by relationship in workbook order. Only internal targets can be resolved. ZIP expansion and result cells have separate bounds. The default grid limit is 1,048,576 cells, configurable to 16,777,216. A fixed range checks all row and column coordinates and interprets only the selected cells. The reader ignores dimension hints, expands rich text to plain text, distinguishes absent cells from empty text and leaves formulas unevaluated. External links, shared and array formulas, macros, charts and rich layout are outside this cell exchange profile.

[Spreadsheet values](https://learn.microsoft.com/en-us/office/open-xml/spreadsheet/how-to-retrieve-the-values-of-cells-in-a-spreadsheet) use their cell type and style reference. Common built-in and custom date formats support the [1900 and 1904 systems](https://support.microsoft.com/en-us/excel/date-systems-in-excel). Round serial times to milliseconds. Reject day 60 in the 1900 system. Elapsed-time formats keep their numeric value. New workbooks use ISO civil dates and clocks. Each sheet has 1–1,048,576 rows and 1–16,384 columns on write. Limit sheet names to 31 UTF-16 units, strings to 32,767, formulas to 8,192 and format codes to 255. Up to 1,024 sheets and 4,096 distinct cell styles can be emitted. See the [worksheet example](../guides/data/engineering.md#worksheet-ranges).

## Scientific arrays

`std.formats.npy.Encode` and `Decode` use the [NumPy array format](https://numpy.org/doc/stable/reference/generated/numpy.lib.format.html). Record arrays can contain [named nested fields and subarrays](https://numpy.org/doc/stable/user/basics.rec.html). The descriptor parser accepts literal keys in any order, checks exact byte lengths and refuses object descriptors, executable expressions and overlapping fields. Versions 1 and 2 have Latin-1 headers. The writer uses version 3 for non-ASCII names. Big-endian data is normalized to little-endian output. Unnamed void fields represent padding. The writer zeros those bytes.

A literal header is limited to 1 MiB and 32,768 tokens. Use at most 64 axes including subarray axes, 12 levels of record nesting and 256 named fields at each level. Each field name or title has at most 4,096 Unicode scalars. Each explicit string or void width is at most 1,048,576 units. Record output is limited to 2,147,483,647 bytes. See [field layout](../guides/data/engineering.md#field-layout) and the [NPY cases](../../../library/tests/cases/formats/npy.hap). <!-- checkout -->

`std.formats.netcdf.Encode` and `Decode` exchange [classic and 64-bit offset files](https://docs.unidata.ucar.edu/nug/current/file_format_specifications.html) and [CDF-5](https://parallel-netcdf.github.io/doc/c-reference/pnetcdf-c/CDF_002d5-file-format-specification.html). Use at most 1,024 dimensions, 32 axes per variable, 65,535 variables, 65,535 attributes per list and 256 UTF-8 bytes per NFC name. These in-memory operations limit the complete file to 2,147,483,647 bytes in every edition. Offsets and record lengths are checked before the payload is reshaped. Aligned gaps before fixed variables or the record section are allowed. A lone record variable has no padding between slabs. An unknown record count requires whole records up to the exact end of input. Unsupported editions, malformed headers, overlapping areas and truncated records return `invalid`. See [record variables](../guides/data/engineering.md#record-variables).

`std.formats.hdf5.Encode` and `Decode` use the [HDF5 file format](https://support.hdfgroup.org/documentation/hdf5/latest/_f_m_t3.html) with eight-byte offsets and lengths. A superblock may start at zero or follow a power-of-two user block of at least 512 bytes. Numeric values retain their fixed-width integer or IEEE type, including scalars. For two matching f32 or f64 planes use `array` and `imaginary`. Compound fields must be packed as `real` and `imag` in that order. Attributes also accept scalar text. Local hard links form a tree. Cycles, aliases, duplicate names, external storage and unknown filters fail with `invalid`.

The writer emits v1 object headers and compact links, fixed UTF-8 attributes and either contiguous storage or fixed chunks. The reader accepts superblock versions 0 through 3, v1 and v2 headers, symbol tables, compact and indexed links and attributes, and local variable-length string attributes. Indexed names use v2 B-trees and unfiltered fractal heaps with managed or indirectly indexed large objects. Numeric storage can be compact, contiguous or chunked. Chunk indexes include v1 and v2 B-trees, single chunks, implicit addresses, paged or unpaged fixed arrays and standard 32-bit extensible arrays with 16 initial block elements and 1,024-element pages. Reading a growing dimension takes a snapshot of its current extent. The supported filter order is shuffle, DEFLATE, Fletcher32. A skipped filter is recorded per chunk. Filtered metadata heaps, nonstandard extensible array parameters, shared object messages and arbitrary compound types are excluded.

The file is bounded to 512 datasets, 1,024 objects including the root, 32 group levels, 256 attributes per object, 1 MiB per object header or indexed collection and 16 MiB for headers, attribute payloads, indexed links and decoded text together. Array data has a 256 MiB budget. Chunk counts are limited to 65,536 per dataset. See [grouped measurements](../guides/data/engineering.md#grouped-measurements) for the value model.

The [MAT format](https://www.mathworks.com/help/pdf_doc/matlab/matfile_format.pdf) uses column-major storage. `std.formats.mat` reads big-endian and little-endian Level 4 and 5 data and writes little-endian files. Level 4 accepts 2D f64, f32, i32, i16, u16 and u8 matrices. Level 5 adds logical data and all native fixed-width numeric kinds, higher ranks, inline small elements and optional zlib compression per variable. An integer payload can represent a wider declared numeric class. Up to 65,535 unique names of 1–63 ASCII identifier bytes and a 256 MiB total numeric payload are allowed. Each expanded Level 5 element is limited to 256 MiB.

[Version 7.3](https://www.mathworks.com/help/matlab/import_export/mat-file-versions.html) shares the HDF5 limits above. It accepts a maximum of 512 nonempty root arrays with numeric or logical class attributes. Complex arrays use f32 or f64 planes. A 512-byte user block carries the file identification. Cell arrays, sparse matrices, structures, strings and object references are outside the MAT profile. See the [numeric exchange cases](../../../library/tests/cases/formats/mat.hap). <!-- checkout -->

## Model files

The [model file codecs](../guides/formats/models.md) exchange byte vectors. File selection, access grants, limits on incoming file size and any execution of a model stay with the caller. A successful decode returns a complete model. An unsupported or malformed input never supplies a partial tensor directory.

| Codec | Checked boundary |
| --- | --- |
| `std.formats.safetensors` | String metadata, exact byte widths, unique tensor names and complete, disjoint payload coverage. Offsets exclude the header. |
| `std.formats.gguf` | Little-endian version 3, typed metadata, relative alignment, reversed storage dimensions and block lengths. Packed quantization data stays opaque. |
| `std.formats.onnx` | Dense inline inference graphs, operator-set domains, typed ports, ordered definitions, attribute discriminants and initializer lengths. External references are rejected without resolution. |

The [scientific array owner](../../../library/packages/formats/scientific/densewire.hap) checks dense widths and shapes before reshaping, including zero extents. A scalar has shape `⍳ 0` and one cell.

## Example · Preserve the type of a field

A warehouse code is text, even when it contains only digits. Test a wire round trip with a leading zero and an exact quantity.

```hapanta
"Codes survive a JSON round trip" ⊨
    row ← ⟨code: "007", quantity: 3⟩
    shape ← ⟨code: text, quantity: ℤ⟩
    wire ← std.formats.json.Encode row
    ⟨decoded: restored⟩ ↞ shape std.formats.json.Decode wire
    restored ≡ row
    restored.code ≡ "007"
```

The target form enters at decoding. If the external source writes a number in place of `"007"`, decide how to handle the schema change before making application calls. The [format fixtures](../../../library/tests/cases/formats/json-csv.hap) add depth and item budgets and incremental CSV cases.

## A wire contract is a decision

A public data interchange contract owns its field spelling, units, range and version. Keep it separate from an internal record that may evolve faster. A provider reads at most its configured byte budget. A decoder verifies the representation. A domain equation validates meaning. Only then may a state-changing request start. Keep invalid input, a valid but unsupported version and a valid request rejected by the business as different answers.

### JSON

| Call | Required result |
| --- | --- |
| `std.formats.json.Encode value` | UTF-8 bytes for the supported domain. Unsupported forms and nonfinite numbers violate the encoder's contract. Validate external data first. |
| `target std.formats.json.Decode bytes` | `⟨decoded: value⟩` conforming to the entire supplied form, or `⟨malformed: ⟨⟩⟩`. The target must be an admissible form and the data a positional byte vector. |
| `target std.formats.json.DecodeWithin ⟨bytes,limits⟩` | Same success and malformed results, plus `⟨limit: name⟩`. Nonnegative exact limits on `bytes`, `depth`, `items` and `digits`. All fields must match. |
| `target std.formats.json.DecodeCanonicalWithin ⟨bytes,limits⟩` | Use the same target and limits as `DecodeWithin`. Return `decoded` only if encoding that value reproduces these exact bytes. A valid value with another spelling returns `⟨noncanonical: ⟨⟩⟩`. Malformed input and limit failures keep their original tags. |
| `target std.formats.json.ProjectWithin ⟨bytes,limits⟩` | Require the selected fields. Validate and discard other fields in ordinary records, including nested records and records in arrays. Return the same `decoded`, `malformed` or `limit` alternatives. |

For protocols that prescribe Hapanta's `Encode` output, `DecodeCanonicalWithin` combines a full bounded decode with an exact round trip. This is specific to the target form and this encoder. For example, `{"x":0}` and `{"x":-0}` decode to the same integer. Only the first reproduces the input bytes. Compact objects with unescaped field names in output order and simple scalar values can prove the match while parsing. Other inputs use a byte comparison after encoding.

Use [RFC 8259](https://www.rfc-editor.org/rfc/rfc8259.html) syntax with a stricter, schema-directed profile.

- Accept exactly one value with permitted surrounding whitespace. Reject invalid UTF-8, isolated surrogate escapes, duplicate decoded field names, missing required fields, wrong tags, nonconforming numbers and trailing content. The two strict decoders also reject additional fields. No repair, comments or code evaluation.
- The [Hapanta codec](../../../library/packages/formats/json/json.hap) supports text, flags, unit as `{}`, `ℤ`, all signed and unsigned 8-, 16-, 32- and 64-bit integer widths, finite `f32` and `f64`, records, closed alternatives and rectangular arrays of supported forms. An integer target accepts an integer token. A decimal point or exponent is a different representation. JSON `null` has no automatic conversion to a typed value. Use the document cursor below to distinguish explicit null from an absent key.
- Wire arrays carry nesting, without axis names. The target restores names and verifies repeated dimensions across fields. After an empty outer array an unknown inner extent cannot be invented. `ℤ[0,3]` can decode `[]`. `ℤ[0,·]` cannot recover its final extent from those bytes. A generic interchange format needing the whole shape must send it.
- Emit a finite float with enough precision to recover the value at its declared width including the sign of zero. Large exact integers need an agreed peer representation. A peer limited to binary floats may require a separate decimal-text field. Record order is immaterial. Diagnostic formatting and signing formats have no role in this codec.
- For `DecodeWithin` check the total byte limit first. Traverse left to right with root depth one, counting each value once, including containers. At a value start check depth before total items. Count decimal digits per numeric token including exponent digits. Stop at the first established failure. A schema alternative cannot multiply the input budget by retrying every candidate. Cap parser workspace and retained diagnostics independently. A smaller host safety ceiling must be declared in the profile.
- The reader scans the bytes for token boundaries, then walks the form with an explicit stack. The public depth budget counts wire values. A separate safety ceiling of 128 also counts entry into alternatives. A failed candidate restores the cursor and item count. A limit result ends the whole attempt.
- For a plain string or a compact vector of booleans, integers, strings or flat records the reader can check spans together. It accepts a vector through this path only when every field, extent and limit agrees. A record column must use the same key at each row, and its values must pass the complete token grammar for that field. Escapes in objects, changing key order, unsupported fields and tighter budgets return to the ordered reader. The [record cases](../../../compiler/tests/app/json_columns_test.go) cover punctuation in strings, reordered fields, missing keys and exact item counts.

The round-trip law applies when the target supplies every unrecoverable shape, the representation is admissible and resource limits permit the value. See the [examples](../../../compiler/tests/regression/json.hap) and [Go checks](../../../compiler/tests/app/json_decode_test.go) for empty axes, exponent overflow, truncation at every byte, escaped duplicate keys, exact limit boundaries, negative zero and hostile nesting.

### Selecting fields from a larger document

Use projection when an upstream service owns the response and may add fields. An omitted value may be `null`, an object, an array of unrelated values, a string, a flag or a number. The reader validates its token grammar without converting discarded numbers to a machine type. It still charges the complete input against the byte limit, counts nested values, enforces depth and checks digits per number. An invalid escape or trailing comma in an omitted subtree rejects the document.

The reader retains decoded names in each open object to detect duplicates, including escaped spellings of the same name. It checks duplicate omitted names when that object closes. A limit reached while reading the object can therefore take precedence. Projection keeps alternative tags closed and `unit` accepts only an empty object. Extra fields cannot turn `{"ok":1,"error":"unexpected"}` into a successful single-tag result. Use the strict decoder for an interface that treats unknown fields as errors.

```hapanta
"Project a queue response into a named array" ⊨
    job ← ⟨id: ℤ, ready: flag⟩
    cap ← ⟨bytes: 512, depth: 5, items: 32, digits: 8⟩
    wire ← b"[{\"id\":12,\"ready\":true,\"audit\":[null,{\"by\":\"a\"}]}]"
    spec ← ⟨bytes: wire, limits: cap⟩
    ⟨decoded: jobs⟩ ↞ job[row:·] std.formats.json.ProjectWithin spec
    jobs.id ≡ [12]@[row]
    (job[row:·] std.formats.json.DecodeWithin spec) ≡ ⟨malformed: ⟨⟩⟩
```

### Inspecting an unknown JSON shape

Use `std.formats.json.ParseWithin ⟨bytes,limits⟩` when the shape is unknown or a field can be null. It checks the entire input under the same four budgets and returns `⟨parsed: root⟩`, `malformed` or `limit`. No cursor escapes if an unrelated value is invalid. The parser accepts mixed arrays, nulls and numeric spellings that exceed a machine width. Conversion to a chosen numeric form can still fail.

```hapanta
limits ← ⟨bytes: 4096, depth: 8, items: 128, digits: 24⟩
wire ← b"{\"items\":[{\"id\":12},null],\"price\":1.20e+3}"
"Missing, null and a typed value are distinct" ⊨
    ⟨parsed: root⟩ ↞ std.formats.json.ParseWithin ⟨bytes: wire, limits: limits⟩
    (root std.formats.json.At "note") ≡ ⟨absent: ⟨⟩⟩
    ⟨found: items⟩ ↞ root std.formats.json.At "items"
    ⟨elements: children⟩ ↞ std.formats.json.Elements items
    (std.formats.json.Kind children[1]) ≡ "null"
    (⟨id: u16⟩ std.formats.json.As children[0]) ≡ ⟨decoded: ⟨id: 12u16⟩⟩
    (std.formats.json.Raw (root std.formats.json.At "price").found) ≡ b"1.20e+3"
    (std.formats.json.Entries root).entries.key ≡ "items"‿"price"
```

| Operation | Contract |
| --- | --- |
| `std.formats.json.Kind node` | One of `"object"`, `"array"`, `"string"`, `"number"`, `"boolean"` or `"null"`. |
| `node std.formats.json.At key` | Text selects a decoded object key. An exact integer indexes an array, counting negative positions from the end. Return `found` with the child or `absent` with unit. |
| `std.formats.json.Entries node` | `entries` with ordered `⟨key,value⟩` records. Values are child cursors. |
| `std.formats.json.Elements node` | `elements` with the positional vector of array children. |
| `std.formats.json.Raw node` | Exact UTF-8 bytes for the value, keeping escapes, numeric spelling and interior whitespace. |
| `target std.formats.json.As node` | Use the strict typed reader over this token range. Return `decoded` or `malformed`. The target restores named axes and checks repeated dimensions. |

A selector or traversal inappropriate for a node returns `⟨wrongKind: actualKind⟩`. Cursors share the document buffer and a [container index](../../../library/packages/formats/json/document.hap). Keeping one child keeps the document alive. Use `As` for a typed value or `Raw` for a byte representation. Use `DecodeWithin` directly when the whole schema is known.

The index groups opening tokens, commas and closing tokens by their enclosing container. Selecting an array item reads two neighboring positions. For objects the index retains decoded names in encounter order and a lookup verb over that vector. Repeated lookups reuse the names, including escaped ones. Building and keeping this index costs memory proportional to the document. For a known subset of fields, `ProjectWithin` avoids building the navigation index.

### XML

The `std.formats.xml` module reads UTF-8 bytes and never performs a request. Its profile follows [XML 1.0, fifth edition](https://www.w3.org/TR/REC-xml/) and [Namespaces in XML 1.0](https://www.w3.org/TR/xml-names/). An optional UTF-8 byte order mark and a declaration with version `1.0` are accepted. If present, the encoding must be UTF-8. Use one document element. The reader accepts comments, processing instructions, mixed content, CDATA, decimal and hexadecimal character references and the five predefined entities. It normalizes line endings and literal attribute whitespace before expanding references. An expanded ampersand is data.

A document type declaration, any other markup declaration, an unknown entity, an unbound prefix or duplicate expanded attribute names give a malformed result. The module has no DTD, external entity, schema, XInclude or stylesheet processor. It treats namespace names as identifiers, compares their text exactly and checks binding rules. It does not validate the full IRI syntax of a namespace name. Reading an instruction or a namespace never follows a link.

#### Parse a bounded document

`std.formats.xml.Parse bytes` accepts a positional `u8` vector. `std.formats.xml.ParseWithin ⟨bytes,limits⟩` takes four nonnegative exact integers. Supply all four limits. An unknown option, an unexpected limit or a negative budget is a programming fault. Use an explicit policy for a request or a file. Bound the transport independently, since `ParseWithin` receives an already materialized byte vector.

| Limit | Default | Accounting |
| --- | ---: | --- |
| `bytes` | 16,777,216 | Original octets including the byte order mark and declaration |
| `depth` | 128 | Simultaneously nested elements, counting the root as one even when empty |
| `nodes` | 100,000 | Each element, interior text run, CDATA section, comment and instruction, including an XML declaration. Outside whitespace and closing tags are excluded. |
| `attributes` | 100,000 | Attributes across all elements, including namespace declarations. XML declaration fields are separate. |

A successful read gives `⟨parsed: root⟩`. `⟨limit: name⟩` identifies an exhausted budget. `⟨malformed: ⟨position,code⟩⟩` reports a zero-based byte position and a short reason without copying any input text into the diagnostic. A missing terminator can point just past the last byte. The byte, structure and name checks are separate passes. When several checks fail, the diagnostic belongs to the first pass that detected a failure. No partial tree is returned.

```hapanta
"Choose a field by namespace even if its prefix changes" ⊨
    wire ← b"<d:stock xmlns:d='urn:stock'><d:row sku='007'><d:units>12</d:units></d:row></d:stock>"
    bounds ← ⟨bytes: 4096, depth: 4, nodes: 100, attributes: 50⟩
    ⟨parsed: root⟩ ↞ std.formats.xml.ParseWithin ⟨bytes: wire, limits: bounds⟩
    rows ← root std.formats.xml.Select ⟨uri: "urn:stock", local: "row"⟩
    1 = ≢ rows
    (rows[0] std.formats.xml.Attribute "sku") ≡ ⟨found: "007"⟩
    units ← rows[0] std.formats.xml.Select ⟨uri: "urn:stock", local: "units"⟩
    (u32 std.formats.xml.As units[0]) ≡ ⟨decoded: 12u32⟩
```

Cursors share the validated bytes and index. Holding onto one child keeps the document alive. Extract a value or its bytes when the rest of the tree should be released.

| Operation | Result |
| --- | --- |
| `std.formats.xml.Document node` | The owning document. Its children include the root and any surrounding comments or processing instructions. A declaration and outside whitespace are available through `Raw`. |
| `std.formats.xml.Kind node` | `"document"`, `"element"`, `"text"`, `"cdata"`, `"comment"` or `"instruction"` |
| `std.formats.xml.Name node` | `⟨uri,local,prefix⟩`. The prefix retains the spelling in the file. An instruction has its target as `local`. Unused components are empty text. |
| `std.formats.xml.Position node`, `std.formats.xml.Raw node` | The half-open interval `⟨start,stop⟩` and its original octets. A child may use a namespace declared on an ancestor outside the slice. |
| `std.formats.xml.Text node` | Concatenated descendant text and CDATA in document order. On a leaf, return its data, including the body of a comment or instruction. |
| `std.formats.xml.Attributes node`, `std.formats.xml.Namespaces node` | Source-ordered `⟨name,value⟩` attributes and the separate `⟨prefix,uri⟩` declarations made on this element. |
| `node std.formats.xml.Attribute key` | `⟨found: text⟩` or `⟨absent: ⟨⟩⟩`. An empty value is still present. |
| `std.formats.xml.Children node`, `std.formats.xml.Elements node` | Direct children in source order, or only the direct elements. An empty selection gives a typed empty vector. |
| `node std.formats.xml.Select key`, `node std.formats.xml.Descendants key` | Matching direct or nested elements, excluding the starting node. A text key means no namespace. A record key uses `uri` and `local`, ignoring the original prefix. |

A default namespace applies to unprefixed element names. An unprefixed attribute has no namespace. A prefixed declaration on a tag covers the whole tag, including earlier attributes. Ending an element restores the enclosing scope.

#### Bind an XML value

`root std.formats.xml.Encode value` produces compact UTF-8. `shape std.formats.xml.Decode ⟨root,bytes⟩` reads under the default limits. `shape std.formats.xml.DecodeWithin ⟨root,bytes,limits⟩` applies explicit limits. Both check the document element's expanded name. Passing `limits` to `Decode` is a programming fault. Use `DecodeWithin` to make a budget explicit. `shape std.formats.xml.As node` binds one selected element using its namespace and the default item name.

Use a text `root` for a local name without a namespace. A descriptor `⟨local,uri,item⟩` may set a default namespace and the tag for each vector item. The optional `uri` defaults to empty text and `item` to `"item"`. A record uses one child per field. Reading accepts any field order. Writing uses canonical field order. A vector retains its wrapper even when empty. Labels and lengths come from the requested form. A document carries no Hapanta axis metadata.

```hapanta
"Preserve an empty list and a code with leading zeroes" ⊨
    root ← ⟨local: "response", item: "id"⟩
    shape ← ⟨code: text, ids: u32[·]⟩
    row ← ⟨code: "007", ids: ([] ∷ u32[0])⟩
    bytes ← root std.formats.xml.Encode row
    bytes ≡ b"<response><code>007</code><ids></ids></response>"
    (shape std.formats.xml.Decode ⟨root: root, bytes: bytes⟩) ≡ ⟨decoded: row⟩
```

Scalar fields support text, flags, exact integers, fixed-width integers, binary32 and binary64 numbers and `std.calendar.date`. The values use the same conversions as typed CSV. A unit is an empty structure. A structured value ignores whitespace between elements, comments and instructions. Unexpected attributes, mixed non-whitespace content, missing or extra fields, duplicate fields, mismatched namespaces, invalid scalars and incompatible lengths return `⟨invalid: ⟨code,position⟩⟩` at the offending element. A valid binding gives `⟨decoded: value⟩`. Use the cursor operations for data with attributes or mixed content.

#### Construct an XML tree

`name std.formats.xml.Element text` escapes its text. For a structured element give it `⟨attributes,children⟩`. Either field can be omitted. An attribute is `⟨name,value⟩` with text fields. Use qualified names and explicit `xmlns` attributes for namespaces. Each child is a fragment produced by `Element`, `Chars`, `CData`, `Comment` or `Instruction`. `std.formats.xml.Write` checks the assembled element, including inherited namespace bindings, and returns UTF-8 bytes. Incorrect names, invalid XML characters, illegal comment or instruction delimiters and unbound prefixes in a constructed tree are programming faults. `CData` splits an embedded terminator so it round trips.

```hapanta
"Keep text separate from markup" ⊨
    note ← std.formats.xml.Comment "from stock"
    title ← "name" std.formats.xml.Element "A & B"
    code ← std.formats.xml.CData "example ]]> end"
    data ← std.formats.xml.Chars "<literal/>"
    run ← std.formats.xml.Instruction ⟨target: "view", data: "compact"⟩
    tree ← "part" std.formats.xml.Element ⟨children: note‿title‿code‿data‿run⟩
    ⟨parsed: root⟩ ↞ std.formats.xml.Parse std.formats.xml.Write tree
    (std.formats.xml.Text root) ≡ "A & Bexample ]]> end<literal/>"
    1 = ≢ std.formats.xml.Elements root
```

### YAML

Use `std.formats.yaml` for one UTF-8 data document, such as a service's settings. It reads a [YAML 1.2.2](https://yaml.org/spec/1.2.2/) subset with text keys and finite numbers. Plain scalars and comments use the YAML printable character set, including U+0085. Quoted scalars accept non-C0 characters for JSON compatibility. The module needs no grants. Pass the bytes of a [bundled resource](../../guides/packages.md#read-typed-yaml-settings) or supply a byte vector obtained from a file or a request.

#### Bind known settings

This example keeps the string identifier `"0042"` intact, reads a port into an unsigned 16-bit field and checks an application rule after decoding.

```yaml
service:
  id: "0042"
  port: 8080
  active: true
tags: [desk, internal]
```

```hapanta
"Load and save a service configuration" ⊨
    bytes ← b"service:\n  id: \"0042\"\n  port: 8080\n  active: true\ntags: [desk, internal]\n"
    service ← ⟨id: text, port: u16, active: flag⟩
    settings ← ⟨service: service, tags: text[·]⟩
    limits ← ⟨bytes: 4096, depth: 4, items: 32, digits: 8⟩
    ⟨decoded: config⟩ ↞ settings std.formats.yaml.DecodeWithin ⟨bytes: bytes, limits: limits⟩
    config.service.id ≡ "0042"
    config.service.port > 0u16
    config.tags ≡ "desk"‿"internal"
    (settings std.formats.yaml.Decode std.formats.yaml.Encode config).decoded ≡ config
```

`target std.formats.yaml.Decode bytes` requires all fields and dimensions to match the supplied form. It returns `⟨decoded: value⟩` on success. A duplicate key, an out-of-range value, an unexpected field, a missing field or invalid syntax returns `⟨malformed: ⟨⟩⟩`. An unquoted `0042` resolves to the number 42 and fails a text binding. For a setting that may be absent or null, inspect the mapping before binding.

#### Inspect a document

YAML parsing returns the same indexed values as `std.formats.json.Parse`. Use the JSON navigation and binding operations on these values. `std.formats.yaml.Write` can serialize any selected subtree back to YAML.

```hapanta
"Distinguish a missing field from a null value" ⊨
    bytes ← b"owners:\n  - name: Kim\n    contact: null\n  - name: Lee\n"
    ⟨parsed: root⟩ ↞ std.formats.yaml.Parse bytes
    ⟨found: owners⟩ ↞ root std.formats.json.At "owners"
    ⟨elements: rows⟩ ↞ std.formats.json.Elements owners
    "null" ≡ std.formats.json.Kind (rows[0] std.formats.json.At "contact").found
    (rows[1] std.formats.json.At "contact") ≡ ⟨absent: ⟨⟩⟩
    ⟨found: last⟩ ↞ owners std.formats.json.At ¯1
    (⟨name: text⟩ std.formats.json.As last).decoded.name ≡ "Lee"
    (std.formats.yaml.Write last) ≡ b"name: \"Lee\"\n"
```

| Operation | Result |
| --- | --- |
| `std.formats.yaml.Parse bytes` | Validate the entire document. Return `⟨parsed: root⟩`, `malformed` or `limit`. |
| `std.formats.json.Kind node` | The shared document kinds are `"object"` for a mapping, `"array"` for a sequence, `"string"`, `"number"`, `"boolean"` and `"null"`. |
| `node std.formats.json.At key` | Look up a text key or a zero-based integer index. A negative index counts from the end. Return `found`, `absent` or `wrongKind`. |
| `std.formats.json.Entries node` | Return `entries` containing ordered `⟨key,value⟩` pairs, or `wrongKind`. |
| `std.formats.json.Elements node` | Return `elements` containing sequence items in input order, or `wrongKind`. |
| `target std.formats.json.As node` | Bind just this subtree. Return `decoded` or `malformed`. |
| `std.formats.yaml.Write node` | Emit a document or subtree, preserving mapping order and nulls. |
| `std.formats.yaml.Encode value` | Emit a Hapanta value in the [JSON encoder's value domain](#json) as block YAML. |

Both writers return UTF-8 bytes with two-space indentation and a final LF. They quote strings, escape control characters and write empty collections as `[]` and `{}`. Saving normalizes formatting and numeric spelling. Comments and original quote choices are discarded.

#### Limits and syntax

`std.formats.yaml.ParseWithin ⟨bytes,limits⟩` and `target std.formats.yaml.DecodeWithin ⟨bytes,limits⟩` require four nonnegative exact integers. Exceeding a budget returns `⟨limit: name⟩`. The unqualified operations use these defaults.

| Limit | Default | Counts |
| --- | ---: | --- |
| `bytes` | 16777216 | All input bytes, including comments, optional UTF-8 BOM and line endings |
| `depth` | 128 | The root at depth 1 and one level per child. The shared reader supports at most 128 levels. |
| `items` | 100000 | Containers and values, including nulls. Mapping keys do not count as separate items. |
| `digits` | 1024 | Digits in each numeric scalar, including leading zeroes and exponent digits. Radix prefixes are excluded. |

Bound the incoming file or request separately. The parser receives a complete positional `u8` vector. It normalizes CRLF and CR to LF and checks the byte limit before decoding. Use spaces for indentation. A separated `#` starts a comment outside quoted or block content.

- **Collections.** Use indented mappings and sequences, including `- name: Kim` records and nested lists, or flow collections such as `{ports: [80, 443]}`. Keys are interpreted as text. Quote keys containing punctuation. Duplicate decoded names fail even if quoted differently.
- **Scalars.** Plain words such as `yes`, `on` and dates stay text. Use `true`, `false` and `null` in lower, title or upper case. An empty value or `~` also denotes null. Use decimal integers, decimal fractions, exponents, `0o` octal or `0x` hexadecimal. Quote ambiguous text.
- **Strings.** Double an apostrophe in single quotes. Double quotes support escapes including `\n`, `\x41`, `\u20AC` and `\U0001F331`. A literal block (`|`) keeps line breaks. A folded block (`>`) joins ordinary lines with spaces. Append `-` to strip trailing breaks, `+` to keep them, or leave the default to clip to one existing break. A digit from 1 to 9 sets the indentation relative to the parent.
- **Document boundaries.** Optional `---` and `...` delimit one document. Empty input and comment-only input yield a null node. See [interchange](../guides/formats/interchange.md) for streams, anchors, aliases, explicit scalar tags and fragments. Complex keys, nonfinite numbers and merge-key expansion are outside this profile.

The [YAML tests](../../../library/tests/cases/formats/yaml.hap) exercise forms, nested collections, quoting, limits and failure cases.

### CSV

`std.formats.csv.Parse bytes` consumes an entire UTF-8 byte vector, returning `⟨rows: matrix⟩` with a **positional matrix of texts** or `⟨malformed: offset⟩` with a zero-based byte offset. A missing final token at EOF uses the input length. No header inference, numeric conversion, missing-value inference, trimming or spreadsheet formula evaluation.

The initial dialect follows the quoting conventions of [RFC 4180](https://www.rfc-editor.org/rfc/rfc4180.html). Use comma, double quotes with doubled embedded quotes, CRLF or LF between records and an optional final record terminator. Preserve CR, LF and commas inside quoted fields. Reject bare CR outside them, junk after a closing quote, unterminated quotes and unequal widths. Preserve initial U+FEFF as data. Each blank record has one empty field.

`std.formats.csv.Write matrix` returns UTF-8 bytes with CRLF terminators, quotes every field and doubles embedded quotes. An empty file represents `text[0,0]`. No record can carry zero fields, and a zero-row file cannot carry a positive width without an external schema. Reject those two unrepresentable shapes. A file with just one empty field is distinct from an empty file. The typed operations below treat the header as a separate record.

The [batched CSV guide](../../guides/imports.md) requires an incremental parser that preserves quote, CRLF and partial Unicode state between chunks. `Start` fixes a dialect and resource bounds. `Feed` returns whole completed records and the next state. `Finish` validates EOF. Require the same rows and first error offset at every possible chunk split. A terminal error after earlier records does not retract those records.

The state is sealed. Keep an earlier state to feed a different continuation. `Start ⟨positions: true, limits: limits⟩` adds a `positions` vector to each reply with rows. Each entry is the absolute byte offset of a record's first byte, even when its first byte was in a prior chunk. An empty matrix has an empty offset vector. The optional limits count total `bytes`, bytes per `record` including its line terminator, unquoted bytes per `field`, `rows` and `columns`. A failure reports `⟨limit: ⟨name: text, position: ℤ⟩⟩` or `⟨malformed: ℤ⟩`. With `Start`, a successful `Feed` returns `state` and `rows`. A terminal `Feed` also returns any completed rows from that block.

### Typed CSV records

Use `row std.formats.csv.Decode bytes` for a complete UTF-8 table with a header. Use `row std.formats.csv.Records ⟨header,rows⟩` for batches from an incremental parser after separating the header. Each call accepts a closed record form and returns `⟨records: data⟩` on the `row` axis. The first header determines column positions. It must name each field exactly once in any order. A header alone returns a typed empty vector.

```hapanta
entry ← ⟨id: u16, label: text, day: std.calendar.date, active: flag⟩
input ← b"label,id,active,day\r\n\"Tea, green\",7,true,2024-02-29\r\n"
"Convert by header name, then export to canonical field order" ⊨
    ⟨records: rows⟩ ↞ entry std.formats.csv.Decode input
    rows.id ≡ [7u16]@[row]
    rows[0].day.day ≡ 29
    rows[0].label ≡ "Tea, green"
    (entry std.formats.csv.Decode std.formats.csv.Encode rows) ≡ ⟨records: rows⟩
```

Scalar conversions use the [form binding rules](application.md#bind-request-fields) for text, flags, integers, floats and Gregorian dates. The empty string is text and has no implicit numeric or null value. A malformed CSV input keeps its original byte offset. A `badHeader` reports `empty`, `duplicate` or `unknown` with the column index where applicable, `missing` with an expected name, or `width` with the supplied batch width. Cell conversion returns `⟨invalid: ⟨row,column,field,code⟩⟩` for the earliest failure in row order. Indices start at zero in the data batch and exclude the header. The reply never contains the bad cell.

`std.formats.csv.Encode records` writes the canonical field order, quoted cells and CRLF record endings. It requires a record vector with supported scalar fields, finite numbers and valid dates. A typed empty vector writes only the header. For a chosen header order or another display convention, construct a text matrix and use `Write`.

### Streaming typed CSV

Call `row std.formats.csv.StartRecords options` to accept a header and records over any number of byte chunks. Use the same `Feed` and `Finish` as for a text matrix. The cursor keeps the column order and data row count. The first complete record is the header. Each subsequent record converts against the chosen form. A header can cross chunk boundaries. Always finish after the last successful feed, including when the file ends without a newline.

```hapanta
part ← ⟨name: text, units: u8⟩
"Typed rows retain file positions even when a value spans two chunks" ⊨
    start ← part std.formats.csv.StartRecords ⟨limits: ⟨bytes: 4096, record: 128, rows: 20⟩⟩
    a ← start std.formats.csv.Feed b"units,name\n8,Bolt\n12,Was"
    a.records.units ≡ [8u8]@[row]
    a.positions ≡ [11]@[row]
    b ← a.state std.formats.csv.Feed b"her\n999,Ring"
    b.records.name ≡ ["Washer"]@[row]
    b.positions ≡ [18]@[row]
    last ← std.formats.csv.Finish b.state
    last.invalid ≡ ⟨row: 2, position: 28, column: 0, field: "units", code: "number"⟩
    last.records ⍰ part[row:0]
```

Every reply includes `records` and `positions` on a `row` axis. The first data row has index zero. Each position is the absolute byte offset of the **start of the record**. The header counts toward the parser's row and byte limits. Positions are required and enabled by default. An empty input gives `badHeader`, and a header alone yields empty typed vectors.

* A successful `Feed` also returns `state`. Retain the new cursor and release the old reply when you no longer need its records.
* `Finish` and any error are terminal for this continuation. Errors carry `badHeader`, `invalid`, `malformed` or `limit`. An `invalid` issue extends the batch diagnostic with the original record position and uses the data row index across the file.
* A terminal reply can include records completed before the first error. Deliver that prefix once. To require all-or-nothing publication, stage the output until `Finish` succeeds. The [boundary tests](../../../compiler/tests/app/csv_batches_test.go) split quoted text, UTF-8 and line endings at every byte.

## URI references

Use [RFC 3986](https://www.rfc-editor.org/rfc/rfc3986.html) as the generic reference grammar. Scheme-specific restrictions belong to adapters. Preserve the differences between missing and empty authority, query and fragment, repeated query fields and escaped delimiters. Keep the undecoded components available as text. Never resolve hostnames, open files or include credentials in a diagnostic.

The [Hapanta implementation](../../../library/packages/network/uri/uri.hap) validates bracketed IPv6 with the pure address parser. Dot removal scans segment types from right to left. A parent segment cancels one ordinary segment. The code preserves the last slash, repeated separators and escaped dots. The host checks request targets independently at its HTTP boundary. If normalization would leave a path starting with `//` and no authority, resolution preserves a leading `/.` to keep path data out of the host. This keeps the result valid under [RFC 3986 section 3.3](https://www.rfc-editor.org/rfc/rfc3986.html#section-3.3) and follows the [URL serializer](https://url.spec.whatwg.org/#concept-url-serializer) for this ambiguity.

| Call | Contract |
| --- | --- |
| `std.uri.Parse s` | Valid ASCII URI reference → `reference` with a validated value. Otherwise `invalid` with the offending scalar offset. Empty reference is valid. Validate all percent triplets. |
| `std.uri.Render r` | Reconstruct the reference text exactly, including escape spelling. A normalized cache key is a separate policy. |
| `base std.uri.Resolve r` | For an absolute base and a parsed reference, apply reference resolution including dot-segment removal. Preserve escaped slashes as data. Return the resolved value. |
| `std.uri.Escape s` | Encode one component as UTF-8. Leave only unreserved bytes literal. Use uppercase percent escapes. |
| `std.uri.Unescape s` | Decode once → `decoded` with text or `invalid` with offset for a bad escape or invalid UTF-8. A plus is a plus. Form-encoded query data needs an explicit adapter. |

Parsing and resolving do not authorize a destination. Split path segments before decoding individual segments. `a%2Fb` in one component cannot silently become two routing components. A server applies its routing and authorization policy to the same validated representation. A redirect is a new destination decision.

### Query strings and form bodies

The query and form readers take text without the leading `?` and return `⟨pairs: rows⟩`. The rows preserve input order, repeated names and empty values. Readers ignore empty segments between `&` separators, split each remaining field at its first literal `=` and decode percent escapes once. An invalid escape or invalid UTF-8 produces `⟨invalid: ⟨pair,part,offset⟩⟩`. Count nonempty pairs from zero. The part is `"name"` or `"value"` and the offset counts scalars from zero in that encoded part. Select an input size limit at the transport before parsing.

| Pair of verbs in `std.uri` | Wire and record conventions |
| --- | --- |
| `ParseQuery` and `FormatQuery` | A literal plus remains a plus. Fields have `name`, `value` and `hasValue`. A bare `flag` has empty value and `hasValue: false`. Writing a pair without that flag supplies `=`. A bare name must be nonempty and have an empty value. Spaces become `%20` and plus signs become `%2B`. |
| `ParseForm` and `FormatForm` | A plus represents a space. The pair has `name` and `value`. A bare field becomes a name with an empty value. Output always includes `=`, escapes a literal plus and leaves ASCII letters, digits, `*`, `-`, `.` and `_` unescaped. |

```hapanta
"Decode separators only after finding field boundaries" ⊨
    ⟨pairs: q⟩ ↞ std.uri.ParseQuery "q=a+b&tag=x%26y&tag=y&flag"
    q.value ≡ "a+b"‿"x&y"‿"y"‿""
    (std.uri.FormatQuery q) ≡ "q=a%2Bb&tag=x%26y&tag=y&flag"
    ⟨pairs: fields⟩ ↞ std.uri.ParseForm "q=a+b&symbol=%2B"
    fields.value ≡ "a b"‿"+"
    (std.uri.FormatForm fields) ≡ "q=a+b&symbol=%2B"
```

## CLI and layered configuration

`spec std.app.cli.Parse args` takes a policy value and an already-tokenized positional vector of texts. Source arguments can arrive from [`std.app.process.Arguments`](execution.md#launch-and-processes) or a test. Neither parsing nor help generation contacts the process.

The initial specification is a positional vector of `⟨name: text, takesValue: flag, repeatable: flag, help: text⟩`. Names are unique nonempty lowercase ASCII words optionally joined by single hyphens. An invalid specification violates a programming precondition.

- Recognize `--key` for flags and `--key=value` for options taking text. Keep a supplied empty value distinct from a flag. Accept `--` as the end of options. All other tokens are positional, including a negative number. No abbreviation, response file, shell expansion or hidden global help command.
- Success is `parsed` with `⟨options,positionals⟩`. Preserve encounter order in each. Option items are `⟨flag: name⟩` or `⟨setting: ⟨name,value⟩⟩`. A uniform sequence supports column access such as `options.flag`. A mixed sequence declares both alternatives and supports indexing in the same order. Fail at the earliest argument with `unknown`, `wrongUsage` or `duplicate` carrying its zero-based index. Check name, arity then duplication.
- `std.app.cli.Usage spec` returns text listing the accepted spellings and descriptions in declaration order. Width, color, localization and output are the caller's decisions.

### Command applications

Use `⟨name: "Orchard", resource: "release"⟩ std.app.cli.Version env` to answer `--version`. Embed the release text at build time with `--resource release=VERSION.txt`. The helper reads only the named byte vector in `env.resources`. It trims the UTF-8 text and returns `⟨status: 0, version: "3.2.1", help: "Orchard 3.2.1\n"⟩` for version `3.2.1`. A missing resource, malformed UTF-8, an empty result or embedded ASCII control characters return status 2 and a diagnostic. Use a nonempty display name and resource key without ASCII control characters. The caller chooses when to handle the flag.

`std.app.cli.Command ⟨name,help,options,run⟩` describes one named command. `std.app.cli.Group ⟨name,commands⟩` describes an ordered group. Validate names, duplicate subcommands, option collisions and the explicitly declared help path before executing anything. A selected command inherits only declared shared options. Keep help order stable and never invoke business handlers to display help.

`⎕ tree std.app.cli.Run args` selects one command by exact name and parses its argument tail. A usage error returns a structured diagnostic with argument position and status 2. A help request returns help and status 0. Otherwise perform exactly one handler with the parsed input. The handler supplies a bounded exit status and uses explicit output ports. Ordinary success is 0. The entry maps the report onto the process result. Distinguish invalid arguments, business rejection and partial output. Never treat a broken pipe as proof that no work occurred.

### Configuration snapshots

Each layer has a text `source`, a record of typed `values` and optionally a list of `deleted` names. Use boxes for layers with different structures. Each step reads the next layer directly and opens one box if present. `policy std.app.config.Merge layers` processes them in order. With `"first"` the first definition wins. With `"last"` later layers can override or remove fields. With `"reject"` conflicting declarations are issues. A supplied empty string is a value. Removing a field is an explicit operation.

Validate the whole snapshot before using it. `schema std.app.config.Validate snapshot` accepts a record form or a record containing `form` and `rules`. A rule names a `path` and supplies a predicate over the validated values. The `checked` result preserves per-field provenance. The `errors` result lists `path`, `source` and `reason`. Keep file access and secret acquisition separate from this calculation.

Merge issues come first. The validator then visits required fields in name order, descending into each nested record before continuing with its siblings. Unknown fields follow the required fields in each record. A nested error inherits the source of its top-level setting. A deleted setting retains the source of the deletion. For a setting that never appeared, the source is the empty string.

Fields can share lengths across different levels of the schema. Each successful match passes its dimension bindings to the next field using `⊩`. A failed match leaves all earlier bindings intact, so one bad field cannot impose a new length on the rest of the snapshot. Only a structurally valid snapshot reaches the cross-field predicates. These run in declaration order. In a plain record form, `form` and `rules` are ordinary field names.

```hapanta
"Know which layer changed the port" ⊨
    base ← ⟨source: "defaults", values: ⟨host: "local", port: 80⟩⟩
    user ← ⟨source: "command", values: ⟨port: 8080⟩⟩
    layers ← (⊂ base)‿(⊂ user)
    form ← ⟨host: text, port: ℤ⟩
    ⟨checked: cfg⟩ ↞ form std.app.config.Validate "last" std.app.config.Merge layers
    cfg.values.port ≡ 8080
    cfg.sources.port ≡ "command"
    cfg.sources.host ≡ "defaults"
    ("first" std.app.config.Merge layers).values.port ≡ 80
    ("reject" std.app.config.Merge layers).issues[0].reason ≡ "conflict"
```

## Display numbers and fill templates

The [formatter](../../../library/packages/text/formatting/format.hap) uses ASCII digits and no grouping. `std.text.format.Integer` accepts radix 2 through 36. The width is the minimum magnitude width, in the range 0 through 4096. The sign precedes any zero padding. Magnitudes requiring more than 4096 digits exceed this implementation's limit. `std.text.format.Decimal` scales an exact input by a power of ten, rounds once under the selected policy and inserts a decimal point when `places` is positive. The permitted count is 0 through 2048.

```hapanta
"Render one label using exact arithmetic" ⊨
    code ← std.text.format.Integer ⟨value: 42, radix: 16, width: 4⟩
    amount ← std.text.format.Decimal ⟨value: 9r8, places: 2, rounding: "nearestEven"⟩
    fields ← [⟨name: "id", value: code⟩ ⋄ ⟨name: "price", value: amount⟩]
    label ← std.text.format.Template ⟨pattern: "#{id} costs {price}", fields: fields⟩
    label ≡ ⟨formatted: "#002a costs 1.12"⟩
    (std.text.format.Template ⟨pattern: "{tax}", fields: fields⟩) ≡ ⟨missing: "tax"⟩
```

`Template` recognizes at most 256 slots delimited by braces. Inserted text is copied once. It cannot introduce more slots. Empty names and unbalanced delimiters yield `invalid`. A repeated field name in the supplied bindings can yield `duplicate`. A name absent from those bindings yields `missing` with the first missing name. Exceeding the slot budget yields `limit`. The [display tests](../../../library/tests/cases/text/formatting.hap) cover negative rounding and literal braces inside values. Apply any required escaping at the actual HTML, URI or JSON boundary.


## Build and update markup

[HTML fragment filtering](../guides/text/languages.md#escape-or-filter-html) uses the balanced HTML reader, discards all attributes and serializes only allowed elements and escaped character data.

`tag std.formats.html.Element ⟨text,attributes⟩` accepts name/value pairs and returns a parsed cursor. The existing HTML writer renders escaped content and void tags. Supplying text for a void element gives `invalid`. This is a markup builder for trusted tag and attribute names. It does not sanitize links or event handlers.

`node std.web.dom.At path` follows zero-based child indices including text and comments. An empty path refers to the current node. `Replace` accepts `⟨path,with⟩` where `with` is an element cursor. It reparses the resulting subtree under the XML limits. Keep the new root for subsequent edits. Original positions continue to refer to the unchanged input.

## Edit Markdown and produce PDF

The [Markdown tree](../guides/formats/publishing.md#read-and-edit-markdown) retains scalar and line offsets, literal escapes, inline children, recognized delimiters, per-cell alignment and list ancestry. `Parse` and `Inline` bound UTF-8 input at 16 MiB. `Write` emits source for an edited tree. `Links` resolves forward definitions. `Headings` returns parent indices. `Render` applies its HTML escaping and link policy after parsing.

The [structured PDF writer](../guides/formats/publishing.md#produce-a-printable-document) takes pages, resources, destinations, metadata and preorder outlines. Its numbered binary objects and streams use octet offsets. Text can use a standard printable ASCII face or embedded Unicode TrueType data. Existing short line vectors retain the Courier profile. The [integration test](../../../compiler/tests/app/structured_publishing_test.go) checks the cross-reference table, zlib payloads and subset checksums.
