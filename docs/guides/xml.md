# Read a supplier's XML delivery

[Guides](README.md) · [XML contracts](../library/catalog/formats.md#xml)

A supplier sends a delivery identifier, date and quantity. Two warehouses use different prefixes for the same XML namespace. The receiving system needs one short receipt, with the original identifier intact.

Create a `data` directory and save this UTF-8 document as `data/delivery.xml`.

```xml
<d:delivery xmlns:d="urn:stock" id="007 &amp; B">
  <d:details>
    <d:units>12</d:units>
    <d:day>2026-03-01</d:day>
  </d:details>
</d:delivery>
```

Save the following program as `receive.hap`. These operations are part of the standard library's trial API.

```hapanta
supplier ← "urn:stock"
details ← ⟨day: std.calendar.date, units: u32⟩
limits ← ⟨bytes: 65536, depth: 6, nodes: 100, attributes: 20⟩

Receive bytes ←
    ⟨parsed: root⟩ ↞ std.formats.xml.ParseWithin ⟨bytes: bytes, limits: limits⟩
    name ← std.formats.xml.Name root
    (name.uri ≢ supplier) ∨ name.local ≢ "delivery" : ⟨bad: "delivery"⟩
    ⟨found: id⟩ ↞ root std.formats.xml.Attribute "id"
    id ≡ "" : ⟨bad: "id"⟩
    parts ← root std.formats.xml.Select ⟨uri: supplier, local: "details"⟩
    1 ≠ ≢ parts : ⟨bad: "details"⟩
    ⟨decoded: row⟩ ↞ details std.formats.xml.As parts[0]
    ⟨receipt: "receipt" std.formats.xml.Encode row ∪ ⟨id: id⟩⟩

"A default namespace works too" ⊨
    head ← "<delivery xmlns='urn:stock' id='09'><details>"
    rest ← "<day>2024-02-29</day><units>5</units></details></delivery>"
    ⟨receipt: bytes⟩ ↞ Receive std.text.Utf8 head , rest
    bytes ≡ b"<receipt><day>2024-02-29</day><id>09</id><units>5</units></receipt>"

"A familiar name from another namespace is rejected" ⊨
    (Receive b"<delivery xmlns='urn:other' id='09'/>") ≡ ⟨bad: "delivery"⟩

⎕ Main env ⇐
    input ← ⎕ env.files std.io.fs.ReadBytes ⟨path: "delivery.xml", limit: limits.bytes⟩
    ¬ ("bytes" ⍙ input).exists : ⟨status: 2, diagnostic: "Cannot read delivery.xml within 64 KiB"⟩
    result ← Receive input.bytes
    ¬ ("receipt" ⍙ result).exists : ⟨status: 2, diagnostic: "Check the delivery document"⟩
    ⟨decoded: message⟩ ↞ std.text.FromUtf8 result.receipt
    _ ← ⎕ std.io.console.Print message
    0
```

Run the two tests and then the program. Only the second command needs access to files.

```powershell
hapanta test receive.hap
hapanta run receive.hap --grant files=read:data
```

The receipt keeps the leading zeroes, escapes the ampersand once and puts the record fields in canonical order.

```xml
<receipt><day>2026-03-01</day><id>007 &amp; B</id><units>12</units></receipt>
```

## Try a different supplier

* Rename `d` to `w` in the declaration and on all the tags. The receipt is identical because the namespace name stays `urn:stock`. Change that name and the program reports an error.
* Add a `d:note` next to `d:details`. The outer envelope is open to extensions. Only one direct `details` element in the supplier namespace may supply the receipt. Move the note inside `d:details` and the record check rejects the extra field.
* Change the date to `2026-02-29` or the quantity to `-1`. Neither input produces a receipt. The diagnostic excludes the identifier and document contents.

## Choose a boundary

Use cursors for the envelope because its identifier is an attribute. The details record has a fixed set of fields, so `std.formats.xml.As` can verify the entire element. For a document made entirely of records, vectors and scalars, [`std.formats.xml.DecodeWithin`](../library/catalog/formats.md#bind-an-xml-value) can check the root name and bind the value in one call.

`ReadBytes` limits the size of the file before parsing. The XML limits also bound nesting and the total numbers of nodes and attributes. A cursor retains the complete document. For a service, put a size limit on the incoming message as well. See the [XML profile](../library/catalog/formats.md#xml) for the accepted syntax and error results.
