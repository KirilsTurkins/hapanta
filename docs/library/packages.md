# Standard library packages

[Library](README.md) · [Module index](modules.md) · [Guides by task](guides/README.md) · [Installed files](sources.md)

Use `std.formats.xml.Parse` in an application. To change it, start at [formats/xml](../../library/packages/formats/xml/xml.hap). To find out which packages supply its implementation, ask the installed compiler.

```powershell
hapanta standard --packages std.formats.xml
hapanta source std.formats.xml.Parse --path
hapanta standard --used receive.hap
```

The first command lists the package that owns XML and its transitive dependencies. The second locates the actual source. The third lists the public members selected for a particular program. Substitute the path to your own source file for `receive.hap`.

The [delivery guide](../guides/xml.md) supplies `receive.hap`. <!-- checkout -->

## Browse a family

```powershell
hapanta standard --modules hapanta/web/http
hapanta standard --modules std.mail
hapanta standard std.formats
hapanta standard --bindings std.formats
hapanta standard --packages hapanta/directory/ldap
```

Use `--modules` to list the public paths, owning packages, source files and member counts. A query like `std.mail` follows public names. A query like `hapanta/web/http` follows directory boundaries, so it includes `web/http/v2` and excludes `web/websocket`. The `--packages` view follows imports. An exact module or member selects its owner. A namespace without its own members, such as `std.formats`, selects all of its children.

Use `hapanta standard std.formats` for the members in every child of `std.formats`, or add `--bindings` to see which native operations they reach. A module that also has children, such as `std.http`, selects only its own members. Use `hapanta standard --modules std.http` to see the children. The `source` command needs a specific module or member.

To see who uses shared helpers in one package, run `hapanta standard --helpers hapanta/core/boxes`. Each row shows the definition, the number of different calling modules, the first source location and the callers. The count covers the installed library before application pruning. Zero signals a helper whose visibility may be narrowed.

## How to read an import

The [library workspace](../../library/packages/workspace.hap) lists the member directories. Each path identifies a single package under `hapanta/`. The parent folders group related work. They add no implicit imports and have no dependency privileges. A client can use the JSON package without bringing in HTTP or a server.

The [XML manifest](../../library/packages/formats/xml/package.hap) declares the dependencies that its modules use directly.

<!-- stdlib:manifest:std.formats.xml -->

```hapanta
⟨
    name: "hapanta/formats/xml",
    needs: ⟨
        boxes: "hapanta/core/boxes",
        escaping: "hapanta/text/escaping",
        math: "hapanta/math/numbers",
        unicode: "hapanta/text/unicode",
        values: "hapanta/formats/scalars"
    ⟩,
    exposes: "xml"‿"write"‿"plist"‿"nodes"‿"characters"
⟩
```

<!-- /stdlib:manifest:std.formats.xml -->

In the [XML reader](../../library/packages/formats/xml/characters.hap), `unicode.ascii.HexDigit` selects the `unicode` dependency, its `ascii` module and the shared `HexDigit` equation. The [bytes decoder](../../library/packages/core/bytes/bytes.hap) and [URI decoder](../../library/packages/network/uri/uri.hap) use that same equation. A [typed XML field](../../library/packages/formats/xml/bind.hap) uses `values.scalar.Read`. CSV and request forms share the same conversion rules.

XML and JSON accumulate equally sized runs with [boxed chunks](../../library/packages/core/boxes/chunks.hap). The same balanced reduction assembles completed records in CSV and file I/O. A caller supplies the result type for empty input. [Item handling](../../library/packages/core/boxes/items.hap) opens one layer for consumers that accept both boxed records and ordinary values. Neither helper exposes a public module.

The [percent codec](../../library/packages/text/escaping/percent.hap) belongs to `text/escaping`. JSON Pointer, YAML tags, MIME parameters, data channels and URI components share its UTF-8 validation and error positions. None of the document decoders needs a network transport to read an escape.

For protocol text, [field parsing](../../library/packages/text/fields) shares quoted strings, delimiter handling and token checks. Callers still choose the grammar. The ASCII digit limit for a mail header differs from the limit for an SDP attribute. A literal tab is valid in some HTTP field values but invalid in the fields that use the stricter single-line check.

The same principle applies below the public surface. [Optional fields](../../library/packages/core/records/option.hap) use one fallback rule. A present false, zero or empty string survives the probe. Only an absent field selects the default. Protocols share the [fixed-width writers](../../library/packages/core/bytes/fixed.hap), [bit and offset operations](../../library/packages/core/bytes/bits.hap) and [byte sequences](../../library/packages/core/bytes/parts.hap). The surrounding protocol still checks its own lengths, field limits and error policy.

There are three visibility levels.

| Source | Who can use it |
| --- | --- |
| `here.tags.Open` in XML | Files of this package. The `tags` module is absent from `exposes`. |
| `unicode.ascii.HexDigit` in XML | Packages that declare the text dependency. The text package exposes `ascii` to other library packages. |
| `std.text.Utf8` in an application | Callers of the public edition. The [module index](modules.md) lists its contracts. |

Registering a public module and exposing a module to another package are separate decisions. A consumer inside the library uses its declared aliases and `here`. An application gets the published `std` interface and the dependencies in its own workspace. It cannot reach private code by inventing a package name. Only an installed module registered to its owner may refer to a native provider.

## Package index

The [catalog](catalog/README.md) describes the contracts and access roles of individual operations. These rows describe the imports that implement them. <!-- checkout -->

In the last column, `unicode=text/unicode` means the local alias `unicode` resolves to `hapanta/text/unicode`. A dash means there are no entries. A module under **Peers only** has no public `std` name. Package links open the manifest with its exposed modules. To list public names for an owner, use `hapanta standard --modules hapanta/formats/xml` with the package path you need. Source module counts include files for peers and private siblings.

<!-- stdlib:packages -->

| Domain | Packages | Source modules | Public modules |
| --- | ---: | ---: | ---: |
| [Application](#application) · [std.app](modules.md#app) · [std.telemetry](modules.md#telemetry) | 9 | 29 | 18 |
| [Compression](#compression) · [std.compress](modules.md#compress) | 7 | 20 | 12 |
| [Concurrency](#concurrency) · [std.task](modules.md#task) | 2 | 6 | 3 |
| [Core](#core) · [std.algorithm](modules.md#algorithm) · [std.array](modules.md#array) · [std.bytes](modules.md#bytes) · [std.collections](modules.md#collections) · [std.math](modules.md#math) | 8 | 61 | 33 |
| [Data](#data) · [std.data](modules.md#data) · [std.formats](modules.md#formats) | 4 | 29 | 16 |
| [Development](#development) · [std.dev](modules.md#dev) | 8 | 35 | 22 |
| [Directory](#directory) · [std.ldap](modules.md#ldap) · [std.scim](modules.md#scim) | 10 | 42 | 11 |
| [Formats](#formats) · [std.calendar](modules.md#calendar) · [std.cbor](modules.md#cbor) · [std.contacts](modules.md#contacts) · [std.encoding](modules.md#encoding) · [std.formats](modules.md#formats) · [std.geo](modules.md#geo) · [std.text](modules.md#text) · [std.web](modules.md#web) | 30 | 229 | 66 |
| [Graphics](#graphics) · [std.graphics](modules.md#graphics) | 4 | 14 | 9 |
| [Math](#math) · [std.collections](modules.md#collections) · [std.graph](modules.md#graph) · [std.math](modules.md#math) | 12 | 66 | 45 |
| [Media](#media) · [std.image](modules.md#image) · [std.media](modules.md#media) | 20 | 86 | 58 |
| [Messaging](#messaging) · [std.jmap](modules.md#jmap) · [std.mail](modules.md#mail) · [std.net](modules.md#net) · [std.rpc](modules.md#rpc) | 27 | 99 | 38 |
| [ML](#ml) · [std.ml](modules.md#ml) | 6 | 15 | 11 |
| [Network](#network) · [std.cbor](modules.md#cbor) · [std.coap](modules.md#coap) · [std.net](modules.md#net) · [std.realtime](modules.md#realtime) · [std.uri](modules.md#uri) | 36 | 148 | 61 |
| [Security](#security) · [std.auth](modules.md#auth) · [std.crypto](modules.md#crypto) · [std.jose](modules.md#jose) | 14 | 52 | 22 |
| [Storage](#storage) · [std.app](modules.md#app) · [std.storage](modules.md#storage) | 10 | 17 | 14 |
| [System](#system) · [std.app](modules.md#app) · [std.hardware](modules.md#hardware) · [std.io](modules.md#io) · [std.ipc](modules.md#ipc) · [std.os](modules.md#os) | 14 | 73 | 40 |
| [Text](#text) · [std.parse](modules.md#parse) · [std.text](modules.md#text) | 10 | 62 | 26 |
| [Time](#time) · [std.calendar](modules.md#calendar) · [std.time](modules.md#time) | 4 | 12 | 5 |
| [UI](#ui) · [std.tui](modules.md#tui) · [std.ui](modules.md#ui) | 5 | 35 | 5 |
| [Web](#web) · [std.dav](modules.md#dav) · [std.http](modules.md#http) · [std.web](modules.md#web) | 30 | 99 | 44 |
| **Total** | 270 | 1229 | 559 |

### Application

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [application/admission](../../library/packages/application/admission/package.hap) | - | async=concurrency/tasks |
| [application/caching](../../library/packages/application/caching/package.hap) | - | collections=core/collections |
| [application/export/otlp](../../library/packages/application/export/otlp/package.hap) | - | binary=core/bytes boxes=core/boxes deflation=compression/deflate files=system/files grpcwire=messaging/rpc/grpc httpbase=web/http/core lex=text/fields math=math/numbers records=core/records serialization=formats/serialization unicode=text/unicode wire=formats/json |
| [application/jobs](../../library/packages/application/jobs/package.hap) | - | boxes=core/boxes records=core/records |
| [application/registry](../../library/packages/application/registry/package.hap) | - | hashing=core/hashing unicode=text/unicode |
| [application/scheduling](../../library/packages/application/scheduling/package.hap) | - | dates=time/civil lex=text/fields unicode=text/unicode |
| [application/startup](../../library/packages/application/startup/package.hap) | - | records=core/records unicode=text/unicode |
| [application/telemetry](../../library/packages/application/telemetry/package.hap) | - | boxes=core/boxes lex=text/fields math=math/numbers records=core/records unicode=text/unicode wire=formats/json |
| [application/workflows](../../library/packages/application/workflows/package.hap) | - | relational=storage/relational |

### Compression

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [compression/blocks](../../library/packages/compression/blocks/package.hap) | - | binary=core/bytes hashing=core/hashing |
| [compression/brotli](../../library/packages/compression/brotli/package.hap) | - | binary=core/bytes |
| [compression/bzip2](../../library/packages/compression/bzip2/package.hap) | - | algorithms=core/algorithms binary=core/bytes |
| [compression/deflate](../../library/packages/compression/deflate/package.hap) | - | binary=core/bytes |
| [compression/lzma](../../library/packages/compression/lzma/package.hap) | lzchunks | binary=core/bytes |
| [compression/streams](../../library/packages/compression/streams/package.hap) | - | binary=core/bytes blocks=compression/blocks brotlicodec=compression/brotli burrows=compression/bzip2 deflation=compression/deflate lzmacodec=compression/lzma zstandard=compression/zstandard |
| [compression/zstandard](../../library/packages/compression/zstandard/package.hap) | - | binary=core/bytes |

### Concurrency

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [concurrency/streams](../../library/packages/concurrency/streams/package.hap) | byteport | async=concurrency/tasks binary=core/bytes clock=time/clock |
| [concurrency/tasks](../../library/packages/concurrency/tasks/package.hap) | - | clock=time/clock |

### Core

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [core/algorithms](../../library/packages/core/algorithms/package.hap) | keyprobe ranking | boxes=core/boxes |
| [core/arrays](../../library/packages/core/arrays/package.hap) | rolling | boxes=core/boxes |
| [core/boxes](../../library/packages/core/boxes/package.hap) | chunks items | - |
| [core/bytes](../../library/packages/core/bytes/package.hap) | adler bits canonical crc fixed hexadecimal parts radix64 runs | boxes=core/boxes math=math/numbers unicode=text/unicode |
| [core/collections](../../library/packages/core/collections/package.hap) | parents | algorithms=core/algorithms boxes=core/boxes |
| [core/hashing](../../library/packages/core/hashing/package.hap) | digests | binary=core/bytes |
| [core/records](../../library/packages/core/records/package.hap) | fields option | unicode=text/unicode |
| [core/sketches](../../library/packages/core/sketches/package.hap) | - | algorithms=core/algorithms functions=math/functions hashing=core/hashing math=math/numbers |

### Data

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [data/archives](../../library/packages/data/archives/package.hap) | - | archives=system/archives boxes=core/boxes clock=time/clock dates=time/civil scientific=formats/scientific unicode=text/unicode wire=formats/json xmlwire=formats/xml |
| [data/identifiers](../../library/packages/data/identifiers/package.hap) | - | binary=core/bytes math=math/numbers securehost=security/host unicode=text/unicode |
| [data/pipeline](../../library/packages/data/pipeline/package.hap) | - | boxes=core/boxes delimited=formats/csv records=core/records tables=data/tables |
| [data/tables](../../library/packages/data/tables/package.hap) | - | algorithms=core/algorithms boxes=core/boxes |

### Development

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [development/benchmarks](../../library/packages/development/benchmarks/package.hap) | - | children=system/process clock=time/clock |
| [development/generation](../../library/packages/development/generation/package.hap) | - | boxes=core/boxes generator=math/random |
| [development/instrumentation](../../library/packages/development/instrumentation/package.hap) | - | boxes=core/boxes |
| [development/protocols](../../library/packages/development/protocols/package.hap) | envelope | binary=core/bytes boxes=core/boxes files=system/files flow=concurrency/streams lex=text/fields paths=system/paths records=core/records refs=network/uri unicode=text/unicode wire=formats/json |
| [development/release/inventory](../../library/packages/development/release/inventory/package.hap) | - | licenses=development/release/licenses unicode=text/unicode wire=formats/json |
| [development/release/licenses](../../library/packages/development/release/licenses/package.hap) | - | lex=text/fields unicode=text/unicode |
| [development/release/versions](../../library/packages/development/release/versions/package.hap) | - | lex=text/fields unicode=text/unicode |
| [development/testing](../../library/packages/development/testing/package.hap) | - | async=concurrency/tasks boxes=core/boxes children=system/process clock=time/clock editors=development/protocols files=system/files generator=math/random httpbase=web/http/core math=math/numbers records=core/records relational=storage/relational services=web/backend/server startup=application/startup unicode=text/unicode windowing=ui/windows wire=formats/json xmlwire=formats/xml |

### Directory

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [directory/ldap/client](../../library/packages/directory/ldap/client/package.hap) | - | asn=formats/asn1 boxes=core/boxes files=system/files protocol=directory/ldap/protocol sockets=network/transport |
| [directory/ldap/ldif](../../library/packages/directory/ldap/ldif/package.hap) | - | binary=core/bytes boxes=core/boxes ldapwire=directory/ldap/syntax protocol=directory/ldap/protocol records=core/records unicode=text/unicode |
| [directory/ldap/protocol](../../library/packages/directory/ldap/protocol/package.hap) | - | asn=formats/asn1 binary=core/bytes boxes=core/boxes ldapwire=directory/ldap/syntax records=core/records unicode=text/unicode |
| [directory/ldap/schema](../../library/packages/directory/ldap/schema/package.hap) | - | asn=formats/asn1 binary=core/bytes boxes=core/boxes dates=time/civil ldapwire=directory/ldap/syntax math=math/numbers records=core/records unicode=text/unicode |
| [directory/ldap/syntax](../../library/packages/directory/ldap/syntax/package.hap) | attributes syntax | asn=formats/asn1 binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [directory/ldap/url](../../library/packages/directory/ldap/url/package.hap) | - | boxes=core/boxes ldapwire=directory/ldap/syntax records=core/records refs=network/uri unicode=text/unicode |
| [directory/scim/core](../../library/packages/directory/scim/core/package.hap) | - | binary=core/bytes boxes=core/boxes collections=core/collections model=directory/scim/resources queries=directory/scim/query records=core/records refs=network/uri unicode=text/unicode wire=formats/json |
| [directory/scim/events](../../library/packages/directory/scim/events/package.hap) | - | boxes=core/boxes jose=security/jose model=directory/scim/resources records=core/records unicode=text/unicode wire=formats/json |
| [directory/scim/query](../../library/packages/directory/scim/query/package.hap) | attributes filters search | binary=core/bytes boxes=core/boxes instants=time/internet model=directory/scim/resources records=core/records unicode=text/unicode wire=formats/json |
| [directory/scim/resources](../../library/packages/directory/scim/resources/package.hap) | fields fragments identifiers protocol resource schema | binary=core/bytes boxes=core/boxes instants=time/internet lex=text/fields records=core/records refs=network/uri unicode=text/unicode wire=formats/json |

### Formats

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [formats/asn1](../../library/packages/formats/asn1/package.hap) | ber der oid | binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [formats/cbor/codec](../../library/packages/formats/cbor/codec/package.hap) | reader sdnv writer | asn=formats/asn1 binary=core/bytes boxes=core/boxes math=math/numbers unicode=text/unicode |
| [formats/cbor/schema](../../library/packages/formats/cbor/schema/package.hap) | - | binary=core/bytes boxes=core/boxes cborwire=formats/cbor/codec math=math/numbers unicode=text/unicode wire=formats/json |
| [formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap) | - | binary=core/bytes cborwire=formats/cbor/codec clock=time/clock dates=time/civil instants=time/internet math=math/numbers records=core/records unicode=text/unicode |
| [formats/columnar](../../library/packages/formats/columnar/package.hap) | - | arrays=core/arrays binary=core/bytes blocks=compression/blocks boxes=core/boxes deflation=compression/deflate hashing=core/hashing math=math/numbers serialization=formats/serialization unicode=text/unicode zstandard=compression/zstandard |
| [formats/csv](../../library/packages/formats/csv/package.hap) | - | boxes=core/boxes records=core/records unicode=text/unicode values=formats/scalars |
| [formats/encoding](../../library/packages/formats/encoding/package.hap) | - | math=math/numbers unicode=text/unicode |
| [formats/geo](../../library/packages/formats/geo/package.hap) | - | escaping=text/escaping unicode=text/unicode wire=formats/json |
| [formats/gguf](../../library/packages/formats/gguf/package.hap) | - | binary=core/bytes boxes=core/boxes scientific=formats/scientific unicode=text/unicode |
| [formats/json](../../library/packages/formats/json/package.hap) | comments probe unpack writer | boxes=core/boxes escaping=text/escaping math=math/numbers patterns=text/patterns unicode=text/unicode |
| [formats/literals](../../library/packages/formats/literals/package.hap) | - | boxes=core/boxes unicode=text/unicode wire=formats/json |
| [formats/markup](../../library/packages/formats/markup/package.hap) | - | boxes=core/boxes escaping=text/escaping patterns=text/patterns unicode=text/unicode xmlwire=formats/xml |
| [formats/onnx](../../library/packages/formats/onnx/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records scientific=formats/scientific serialization=formats/serialization |
| [formats/organizer/calendar](../../library/packages/formats/organizer/calendar/package.hap) | contentline | dates=time/civil instants=time/internet unicode=text/unicode |
| [formats/organizer/cards](../../library/packages/formats/organizer/cards/package.hap) | clock fields model vdate | boxes=core/boxes dates=time/civil instants=time/internet schedules=formats/organizer/calendar unicode=text/unicode |
| [formats/organizer/contacts](../../library/packages/formats/organizer/contacts/package.hap) | - | boxes=core/boxes cards=formats/organizer/cards instants=time/internet mapping=formats/organizer/json schedules=formats/organizer/calendar unicode=text/unicode wire=formats/json |
| [formats/organizer/json](../../library/packages/formats/organizer/json/package.hap) | jsonline jsonvalue | boxes=core/boxes cards=formats/organizer/cards schedules=formats/organizer/calendar unicode=text/unicode wire=formats/json |
| [formats/organizer/scheduling](../../library/packages/formats/organizer/scheduling/package.hap) | - | instants=time/internet unicode=text/unicode wire=formats/json |
| [formats/organizer/xml](../../library/packages/formats/organizer/xml/package.hap) | - | boxes=core/boxes cards=formats/organizer/cards schedules=formats/organizer/calendar unicode=text/unicode xmlwire=formats/xml |
| [formats/properties](../../library/packages/formats/properties/package.hap) | - | binary=core/bytes boxes=core/boxes codec=text/codecs dates=time/civil math=math/numbers unicode=text/unicode wire=formats/json |
| [formats/publishing](../../library/packages/formats/publishing/package.hap) | - | arrays=core/arrays binary=core/bytes boxes=core/boxes codec=text/codecs deflation=compression/deflate fontwire=formats/sfnt formatting=text/formatting math=math/numbers unicode=text/unicode |
| [formats/safetensors](../../library/packages/formats/safetensors/package.hap) | - | binary=core/bytes boxes=core/boxes scientific=formats/scientific wire=formats/json |
| [formats/scalars](../../library/packages/formats/scalars/package.hap) | scalar | dates=time/civil math=math/numbers unicode=text/unicode |
| [formats/scientific](../../library/packages/formats/scientific/package.hap) | densewire | binary=core/bytes boxes=core/boxes deflation=compression/deflate math=math/numbers unicode=text/unicode |
| [formats/senml](../../library/packages/formats/senml/package.hap) | - | binary=core/bytes cborwire=formats/cbor/codec math=math/numbers records=core/records unicode=text/unicode wire=formats/json xmlwire=formats/xml |
| [formats/serialization](../../library/packages/formats/serialization/package.hap) | capread protowire | binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [formats/sfnt](../../library/packages/formats/sfnt/package.hap) | fontsubset sfnt | binary=core/bytes boxes=core/boxes codec=text/codecs math=math/numbers |
| [formats/xdr](../../library/packages/formats/xdr/package.hap) | - | binary=core/bytes math=math/numbers unicode=text/unicode |
| [formats/xml](../../library/packages/formats/xml/package.hap) | characters nodes write | boxes=core/boxes escaping=text/escaping math=math/numbers unicode=text/unicode values=formats/scalars |
| [formats/yaml](../../library/packages/formats/yaml/package.hap) | - | escaping=text/escaping math=math/numbers unicode=text/unicode wire=formats/json |

### Graphics

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [graphics/drawing](../../library/packages/graphics/drawing/package.hap) | - | binary=core/bytes boxes=core/boxes geometry=graphics/geometry math=math/numbers processing=media/processing rasters=media/images unicode=text/unicode |
| [graphics/fonts](../../library/packages/graphics/fonts/package.hap) | - | boxes=core/boxes fontwire=formats/sfnt unicode=text/unicode |
| [graphics/geometry](../../library/packages/graphics/geometry/package.hap) | - | algebra=math/algebra math=math/numbers |
| [graphics/layout](../../library/packages/graphics/layout/package.hap) | - | boxes=core/boxes |

### Math

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [math/algebra](../../library/packages/math/algebra/package.hap) | euclidean | arrays=core/arrays functions=math/functions math=math/numbers |
| [math/arithmetic](../../library/packages/math/arithmetic/package.hap) | - | math=math/numbers |
| [math/calculus](../../library/packages/math/calculus/package.hap) | - | algebra=math/algebra functions=math/functions math=math/numbers |
| [math/functions](../../library/packages/math/functions/package.hap) | - | math=math/numbers |
| [math/graphs](../../library/packages/math/graphs/package.hap) | - | algebra=math/algebra arrays=core/arrays boxes=core/boxes collections=core/collections math=math/numbers |
| [math/measurement](../../library/packages/math/measurement/package.hap) | - | - |
| [math/numbers](../../library/packages/math/numbers/package.hap) | positional realinput | unicode=text/unicode |
| [math/programming](../../library/packages/math/programming/package.hap) | - | - |
| [math/random](../../library/packages/math/random/package.hap) | - | arrays=core/arrays |
| [math/signals](../../library/packages/math/signals/package.hap) | - | functions=math/functions |
| [math/spatial](../../library/packages/math/spatial/package.hap) | - | arrays=core/arrays boxes=core/boxes math=math/numbers |
| [math/statistics](../../library/packages/math/statistics/package.hap) | orderstat uniforms | algebra=math/algebra arrays=core/arrays functions=math/functions generator=math/random math=math/numbers |

### Media

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [media/audio](../../library/packages/media/audio/package.hap) | channelmap opusframe | binary=core/bytes boxes=core/boxes chunks=media/containers/iff |
| [media/containers/iff](../../library/packages/media/containers/iff/package.hap) | iff | binary=core/bytes boxes=core/boxes |
| [media/containers/iso](../../library/packages/media/containers/iso/package.hap) | isobox | binary=core/bytes |
| [media/containers/matroska](../../library/packages/media/containers/matroska/package.hap) | - | binary=core/bytes boxes=core/boxes math=math/numbers unicode=text/unicode |
| [media/containers/ogg](../../library/packages/media/containers/ogg/package.hap) | - | binary=core/bytes boxes=core/boxes codecs=media/audio unicode=text/unicode |
| [media/containers/transport](../../library/packages/media/containers/transport/package.hap) | - | binary=core/bytes chunks=media/containers/iff |
| [media/devices](../../library/packages/media/devices/package.hap) | - | async=concurrency/tasks rasters=media/images |
| [media/images](../../library/packages/media/images/package.hap) | raster | binary=core/bytes boxes=core/boxes deflation=compression/deflate elementary=media/video isom=media/containers/iso |
| [media/metadata](../../library/packages/media/metadata/package.hap) | - | binary=core/bytes boxes=core/boxes xmlwire=formats/xml |
| [media/models](../../library/packages/media/models/package.hap) | - | binary=core/bytes boxes=core/boxes geometry=graphics/geometry math=math/numbers unicode=text/unicode wire=formats/json |
| [media/portable](../../library/packages/media/portable/package.hap) | - | binary=core/bytes boxes=core/boxes rasters=media/images unicode=text/unicode |
| [media/processing](../../library/packages/media/processing/package.hap) | blend neighborhood srgb | arrays=core/arrays rasters=media/images |
| [media/scientific](../../library/packages/media/scientific/package.hap) | - | binary=core/bytes rasters=media/images unicode=text/unicode |
| [media/streaming/hls](../../library/packages/media/streaming/hls/package.hap) | - | binary=core/bytes boxes=core/boxes lex=text/fields refs=network/uri unicode=text/unicode |
| [media/streaming/rtp](../../library/packages/media/streaming/rtp/package.hap) | - | binary=core/bytes boxes=core/boxes codecs=media/audio elementary=media/video records=core/records security=security/cryptography |
| [media/streaming/rtsp](../../library/packages/media/streaming/rtsp/package.hap) | - | binary=core/bytes lex=text/fields records=core/records refs=network/uri unicode=text/unicode |
| [media/streaming/sdp](../../library/packages/media/streaming/sdp/package.hap) | attributes | binary=core/bytes lex=text/fields unicode=text/unicode |
| [media/textures](../../library/packages/media/textures/package.hap) | - | binary=core/bytes rasters=media/images unicode=text/unicode |
| [media/vector](../../library/packages/media/vector/package.hap) | - | binary=core/bytes boxes=core/boxes drawing=graphics/drawing rasters=media/images unicode=text/unicode xmlwire=formats/xml |
| [media/video](../../library/packages/media/video/package.hap) | nalunit obu | binary=core/bytes |

### Messaging

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [messaging/amqp/v091](../../library/packages/messaging/amqp/v091/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records unicode=text/unicode |
| [messaging/amqp/v1](../../library/packages/messaging/amqp/v1/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records unicode=text/unicode |
| [messaging/irc](../../library/packages/messaging/irc/package.hap) | - | framing=messaging/lines lex=text/fields records=core/records unicode=text/unicode |
| [messaging/jmap/blob](../../library/packages/messaging/jmap/blob/package.hap) | - | binary=core/bytes boxes=core/boxes jmap=messaging/jmap/core records=core/records signatures=web/http/signatures unicode=text/unicode wire=formats/json |
| [messaging/jmap/client](../../library/packages/messaging/jmap/client/package.hap) | - | eventstream=web/events files=system/files flows=security/oauth/protocol httpbase=web/http/core jmap=messaging/jmap/core lex=text/fields records=core/records unicode=text/unicode wire=formats/json |
| [messaging/jmap/core](../../library/packages/messaging/jmap/core/package.hap) | invocation session | records=core/records refs=network/uri unicode=text/unicode wire=formats/json |
| [messaging/jmap/sharing](../../library/packages/messaging/jmap/sharing/package.hap) | - | instants=time/internet jmap=messaging/jmap/core unicode=text/unicode wire=formats/json |
| [messaging/kafka](../../library/packages/messaging/kafka/package.hap) | - | binary=core/bytes blocks=compression/blocks boxes=core/boxes deflation=compression/deflate records=core/records unicode=text/unicode zstandard=compression/zstandard |
| [messaging/lines](../../library/packages/messaging/lines/package.hap) | boundaries crlf | boxes=core/boxes lex=text/fields unicode=text/unicode |
| [messaging/mail/authentication](../../library/packages/messaging/mail/authentication/package.hap) | - | addresses=network/addresses asn=formats/asn1 binary=core/bytes framing=messaging/lines hashing=core/hashing lex=text/fields message=messaging/mail/message records=core/records refs=network/uri security=security/cryptography unicode=text/unicode |
| [messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap) | - | addresses=network/addresses boxes=core/boxes framing=messaging/lines jmap=messaging/jmap/core lex=text/fields message=messaging/mail/message records=core/records unicode=text/unicode wire=formats/json |
| [messaging/mail/message](../../library/packages/messaging/mail/message/package.hap) | comments | boxes=core/boxes framing=messaging/lines instants=time/internet lex=text/fields unicode=text/unicode |
| [messaging/mail/mime](../../library/packages/messaging/mail/mime/package.hap) | - | binary=core/bytes boxes=core/boxes codec=text/codecs escaping=text/escaping framing=messaging/lines lex=text/fields message=messaging/mail/message records=core/records unicode=text/unicode |
| [messaging/mail/reports](../../library/packages/messaging/mail/reports/package.hap) | - | addresses=network/addresses deflation=compression/deflate instants=time/internet lex=text/fields mailauth=messaging/mail/authentication message=messaging/mail/message mimewire=messaging/mail/mime records=core/records refs=network/uri unicode=text/unicode wire=formats/json xmlwire=formats/xml |
| [messaging/matrix](../../library/packages/messaging/matrix/package.hap) | - | addresses=network/addresses boxes=core/boxes files=system/files flows=security/oauth/protocol httpbase=web/http/core lex=text/fields records=core/records refs=network/uri unicode=text/unicode wire=formats/json |
| [messaging/mqtt](../../library/packages/messaging/mqtt/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records unicode=text/unicode |
| [messaging/nats](../../library/packages/messaging/nats/package.hap) | - | binary=core/bytes framing=messaging/lines lex=text/fields records=core/records unicode=text/unicode wire=formats/json |
| [messaging/rpc/capnp](../../library/packages/messaging/rpc/capnp/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files records=core/records serialization=formats/serialization sockets=network/transport |
| [messaging/rpc/client](../../library/packages/messaging/rpc/client/package.hap) | - | files=system/files httpbase=web/http/core |
| [messaging/rpc/connect](../../library/packages/messaging/rpc/connect/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes deflation=compression/deflate files=system/files grpcwire=messaging/rpc/grpc httpbase=web/http/core httpfields=web/http/headers lex=text/fields records=core/records refs=network/uri unicode=text/unicode v2=web/http/v2 wire=formats/json |
| [messaging/rpc/grpc](../../library/packages/messaging/rpc/grpc/package.hap) | envelope grpcbody grpcmeta | async=concurrency/tasks binary=core/bytes boxes=core/boxes deflation=compression/deflate lex=text/fields records=core/records refs=network/uri serialization=formats/serialization unicode=text/unicode v2=web/http/v2 |
| [messaging/rpc/json](../../library/packages/messaging/rpc/json/package.hap) | - | unicode=text/unicode wire=formats/json |
| [messaging/rpc/thrift](../../library/packages/messaging/rpc/thrift/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files records=core/records serialization=formats/serialization sockets=network/transport unicode=text/unicode |
| [messaging/rpc/xml](../../library/packages/messaging/rpc/xml/package.hap) | - | binary=core/bytes boxes=core/boxes math=math/numbers unicode=text/unicode xmlwire=formats/xml |
| [messaging/stomp](../../library/packages/messaging/stomp/package.hap) | - | lex=text/fields unicode=text/unicode |
| [messaging/xmpp](../../library/packages/messaging/xmpp/package.hap) | - | addresses=network/addresses async=concurrency/tasks binary=core/bytes files=system/files flow=concurrency/streams hashing=core/hashing lex=text/fields records=core/records securehost=security/host security=security/cryptography sockets=network/transport unicode=text/unicode xmlwire=formats/xml |
| [messaging/zmq](../../library/packages/messaging/zmq/package.hap) | - | binary=core/bytes unicode=text/unicode |

### ML

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [ml/evaluation](../../library/packages/ml/evaluation/package.hap) | - | generator=math/random |
| [ml/preparation](../../library/packages/ml/preparation/package.hap) | samples | algebra=math/algebra arrays=core/arrays math=math/numbers statistics=math/statistics |
| [ml/supervised](../../library/packages/ml/supervised/package.hap) | - | algebra=math/algebra arrays=core/arrays calculus=math/calculus functions=math/functions math=math/numbers preparation=ml/preparation training=ml/training |
| [ml/tensors](../../library/packages/ml/tensors/package.hap) | - | algebra=math/algebra math=math/numbers records=core/records |
| [ml/training](../../library/packages/ml/training/package.hap) | - | functions=math/functions math=math/numbers |
| [ml/unsupervised](../../library/packages/ml/unsupervised/package.hap) | - | algebra=math/algebra generator=math/random math=math/numbers preparation=ml/preparation statistics=math/statistics training=ml/training |

### Network

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [network/addresses](../../library/packages/network/addresses/package.hap) | hostname idna literal | binary=core/bytes encoding=formats/encoding unicode=text/unicode |
| [network/coap/client](../../library/packages/network/coap/client/package.hap) | - | coapwire=network/coap/wire files=system/files packets=network/packets sockets=network/transport |
| [network/coap/discovery](../../library/packages/network/coap/discovery/package.hap) | - | binary=core/bytes boxes=core/boxes coapwire=network/coap/wire lex=text/fields records=core/records refs=network/uri unicode=text/unicode |
| [network/coap/problem](../../library/packages/network/coap/problem/package.hap) | - | binary=core/bytes boxes=core/boxes cborwire=formats/cbor/codec language=text/language records=core/records refs=network/uri |
| [network/coap/security](../../library/packages/network/coap/security/package.hap) | - | binary=core/bytes cborwire=formats/cbor/codec coapwire=network/coap/wire records=core/records security=security/cryptography |
| [network/coap/wire](../../library/packages/network/coap/wire/package.hap) | fields | binary=core/bytes boxes=core/boxes records=core/records unicode=text/unicode |
| [network/configuration](../../library/packages/network/configuration/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records |
| [network/coordination/membership](../../library/packages/network/coordination/membership/package.hap) | - | binary=core/bytes boxes=core/boxes generator=math/random records=core/records |
| [network/coordination/raft](../../library/packages/network/coordination/raft/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records |
| [network/discovery](../../library/packages/network/discovery/package.hap) | - | binary=core/bytes httpfields=web/http/headers lex=text/fields packets=network/packets records=core/records refs=network/uri unicode=text/unicode |
| [network/dns](../../library/packages/network/dns/package.hap) | - | binary=core/bytes files=system/files httpbase=web/http/core lex=text/fields packets=network/packets records=core/records sockets=network/transport unicode=text/unicode |
| [network/dtls](../../library/packages/network/dtls/package.hap) | - | binary=core/bytes hashing=core/hashing records=core/records securehost=security/host security=security/cryptography |
| [network/filesystems/nfs](../../library/packages/network/filesystems/nfs/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes files=system/files packets=network/packets records=core/records sockets=network/transport unicode=text/unicode |
| [network/filesystems/smb](../../library/packages/network/filesystems/smb/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes codec=text/codecs files=system/files records=core/records security=security/cryptography sockets=network/transport unicode=text/unicode |
| [network/management/netconf](../../library/packages/network/management/netconf/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files instants=time/internet lex=text/fields shell=network/remote/ssh unicode=text/unicode xmlwire=formats/xml |
| [network/management/restconf](../../library/packages/network/management/restconf/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files httpbase=web/http/core lex=text/fields records=core/records refs=network/uri unicode=text/unicode wire=formats/json xmlwire=formats/xml |
| [network/management/snmp](../../library/packages/network/management/snmp/package.hap) | - | asn=formats/asn1 binary=core/bytes boxes=core/boxes hashing=core/hashing packets=network/packets records=core/records security=security/cryptography |
| [network/packets](../../library/packages/network/packets/package.hap) | replies | binary=core/bytes boxes=core/boxes records=core/records sockets=network/transport |
| [network/printing/ipp](../../library/packages/network/printing/ipp/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files httpbase=web/http/core lex=text/fields records=core/records refs=network/uri unicode=text/unicode |
| [network/printing/mib](../../library/packages/network/printing/mib/package.hap) | - | binary=core/bytes boxes=core/boxes |
| [network/proxy](../../library/packages/network/proxy/package.hap) | - | addresses=network/addresses binary=core/bytes files=system/files httpauth=web/http/auth packets=network/packets records=core/records sockets=network/transport unicode=text/unicode v1=web/http/v1 |
| [network/quic](../../library/packages/network/quic/package.hap) | numbers | binary=core/bytes |
| [network/realtime/channels](../../library/packages/network/realtime/channels/package.hap) | dcmap | binary=core/bytes escaping=text/escaping lex=text/fields records=core/records sessions=media/streaming/sdp unicode=text/unicode |
| [network/realtime/signaling](../../library/packages/network/realtime/signaling/package.hap) | - | addresses=network/addresses binary=core/bytes channels=network/realtime/channels lex=text/fields records=core/records sessions=media/streaming/sdp unicode=text/unicode |
| [network/realtime/sip](../../library/packages/network/realtime/sip/package.hap) | - | addresses=network/addresses binary=core/bytes files=system/files httpauth=web/http/auth httpfields=web/http/headers lex=text/fields packets=network/packets records=core/records refs=network/uri sockets=network/transport unicode=text/unicode ws=web/websocket |
| [network/realtime/traversal](../../library/packages/network/realtime/traversal/package.hap) | - | addresses=network/addresses binary=core/bytes records=core/records securehost=security/host security=security/cryptography unicode=text/unicode |
| [network/remote/sftp](../../library/packages/network/remote/sftp/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files records=core/records shell=network/remote/ssh unicode=text/unicode |
| [network/remote/ssh](../../library/packages/network/remote/ssh/package.hap) | strings subsystem | async=concurrency/tasks binary=core/bytes boxes=core/boxes files=system/files hashing=core/hashing records=core/records securehost=security/host security=security/cryptography sockets=network/transport unicode=text/unicode |
| [network/telemetry/dns](../../library/packages/network/telemetry/dns/package.hap) | - | binary=core/bytes cborwire=formats/cbor/codec records=core/records |
| [network/telemetry/flow](../../library/packages/network/telemetry/flow/package.hap) | - | binary=core/bytes boxes=core/boxes records=core/records |
| [network/telemetry/syslog](../../library/packages/network/telemetry/syslog/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files instants=time/internet lex=text/fields packets=network/packets records=core/records unicode=text/unicode |
| [network/time](../../library/packages/network/time/package.hap) | - | binary=core/bytes boxes=core/boxes packets=network/packets security=security/cryptography unicode=text/unicode |
| [network/transfer/ftp](../../library/packages/network/transfer/ftp/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes files=system/files framing=messaging/lines lex=text/fields records=core/records sockets=network/transport unicode=text/unicode |
| [network/transfer/tftp](../../library/packages/network/transfer/tftp/package.hap) | - | binary=core/bytes boxes=core/boxes lex=text/fields records=core/records sockets=network/transport unicode=text/unicode |
| [network/transport](../../library/packages/network/transport/package.hap) | transport | addresses=network/addresses boxes=core/boxes |
| [network/uri](../../library/packages/network/uri/package.hap) | reference syntax | addresses=network/addresses escaping=text/escaping unicode=text/unicode |

### Security

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [security/certificates](../../library/packages/security/certificates/package.hap) | - | addresses=network/addresses asn=formats/asn1 binary=core/bytes boxes=core/boxes dates=time/civil records=core/records security=security/cryptography unicode=text/unicode |
| [security/cryptography](../../library/packages/security/cryptography/package.hap) | hkdf | hashing=core/hashing |
| [security/encoding](../../library/packages/security/encoding/package.hap) | - | binary=core/bytes unicode=text/unicode |
| [security/host](../../library/packages/security/host/package.hap) | - | - |
| [security/identity](../../library/packages/security/identity/package.hap) | - | records=core/records |
| [security/jose](../../library/packages/security/jose/package.hap) | claims compact keys material | binary=core/bytes records=core/records securehost=security/host security=security/cryptography unicode=text/unicode wire=formats/json |
| [security/kerberos](../../library/packages/security/kerberos/package.hap) | - | children=system/process unicode=text/unicode |
| [security/keys](../../library/packages/security/keys/package.hap) | - | asn=formats/asn1 binary=core/bytes boxes=core/boxes records=core/records |
| [security/oauth/client](../../library/packages/security/oauth/client/package.hap) | - | binary=core/bytes files=system/files flows=security/oauth/protocol hashing=core/hashing httpbase=web/http/core jose=security/jose lex=text/fields proofs=security/oauth/proofs records=core/records refs=network/uri securehost=security/host security=security/cryptography unicode=text/unicode wire=formats/json |
| [security/oauth/proofs](../../library/packages/security/oauth/proofs/package.hap) | - | binary=core/bytes flows=security/oauth/protocol hashing=core/hashing httpbase=web/http/core jose=security/jose lex=text/fields records=core/records refs=network/uri securehost=security/host security=security/cryptography unicode=text/unicode wire=formats/json |
| [security/oauth/protocol](../../library/packages/security/oauth/protocol/package.hap) | assertions endpoints parameters tokens | addresses=network/addresses binary=core/bytes jose=security/jose records=core/records refs=network/uri unicode=text/unicode wire=formats/json |
| [security/otp](../../library/packages/security/otp/package.hap) | - | records=core/records security=security/cryptography unicode=text/unicode |
| [security/passkeys](../../library/packages/security/passkeys/package.hap) | - | addresses=network/addresses asn=formats/asn1 binary=core/bytes cborwire=formats/cbor/codec hashing=core/hashing jose=security/jose security=security/cryptography unicode=text/unicode wire=formats/json |
| [security/saml](../../library/packages/security/saml/package.hap) | - | binary=core/bytes clock=time/clock deflation=compression/deflate escaping=text/escaping hashing=core/hashing jose=security/jose refs=network/uri unicode=text/unicode xmlwire=formats/xml |

### Storage

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [storage/cassandra](../../library/packages/storage/cassandra/package.hap) | - | binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [storage/clickhouse](../../library/packages/storage/clickhouse/package.hap) | - | unicode=text/unicode wire=formats/json |
| [storage/embedded](../../library/packages/storage/embedded/package.hap) | - | binary=core/bytes boxes=core/boxes children=system/process unicode=text/unicode wire=formats/json |
| [storage/keyvalue](../../library/packages/storage/keyvalue/package.hap) | - | - |
| [storage/mongodb](../../library/packages/storage/mongodb/package.hap) | - | binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [storage/mssql](../../library/packages/storage/mssql/package.hap) | - | binary=core/bytes boxes=core/boxes codec=text/codecs |
| [storage/mysql](../../library/packages/storage/mysql/package.hap) | - | binary=core/bytes records=core/records unicode=text/unicode |
| [storage/redis](../../library/packages/storage/redis/package.hap) | - | binary=core/bytes boxes=core/boxes files=system/files flow=concurrency/streams framing=messaging/lines lex=text/fields sockets=network/transport unicode=text/unicode |
| [storage/relational](../../library/packages/storage/relational/package.hap) | schema | records=core/records |
| [storage/s3](../../library/packages/storage/s3/package.hap) | - | addresses=network/addresses binary=core/bytes dates=time/civil escaping=text/escaping files=system/files hashing=core/hashing httpbase=web/http/core lex=text/fields security=security/cryptography unicode=text/unicode |

### System

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [system/archives](../../library/packages/system/archives/package.hap) | - | binary=core/bytes boxes=core/boxes codec=text/codecs deflation=compression/deflate lzmacodec=compression/lzma paths=system/paths unicode=text/unicode |
| [system/files](../../library/packages/system/files/package.hap) | - | async=concurrency/tasks boxes=core/boxes flow=concurrency/streams hashing=core/hashing paths=system/paths patterns=text/patterns unicode=text/unicode |
| [system/hardware/bacnet](../../library/packages/system/hardware/bacnet/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes packets=network/packets records=core/records unicode=text/unicode |
| [system/hardware/buses](../../library/packages/system/hardware/buses/package.hap) | - | binary=core/bytes boxes=core/boxes |
| [system/hardware/industrial](../../library/packages/system/hardware/industrial/package.hap) | - | binary=core/bytes boxes=core/boxes |
| [system/hardware/opcua](../../library/packages/system/hardware/opcua/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes files=system/files records=core/records sockets=network/transport unicode=text/unicode |
| [system/hardware/ports](../../library/packages/system/hardware/ports/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes flow=concurrency/streams |
| [system/host/identity](../../library/packages/system/host/identity/package.hap) | - | - |
| [system/host/information](../../library/packages/system/host/information/package.hap) | - | binary=core/bytes clock=time/clock math=math/numbers |
| [system/host/signals](../../library/packages/system/host/signals/package.hap) | - | async=concurrency/tasks binary=core/bytes |
| [system/ipc](../../library/packages/system/ipc/package.hap) | - | async=concurrency/tasks binary=core/bytes flow=concurrency/streams unicode=text/unicode |
| [system/paths](../../library/packages/system/paths/package.hap) | filepath | unicode=text/unicode |
| [system/process](../../library/packages/system/process/package.hap) | - | async=concurrency/tasks boxes=core/boxes records=core/records unicode=text/unicode |
| [system/terminal](../../library/packages/system/terminal/package.hap) | ansi | binary=core/bytes math=math/numbers unicode=text/unicode |

### Text

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [text/codecs](../../library/packages/text/codecs/package.hap) | surrogates | binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [text/distance](../../library/packages/text/distance/package.hap) | - | unicode=text/unicode |
| [text/escaping](../../library/packages/text/escaping/package.hap) | entities percent triplets | binary=core/bytes boxes=core/boxes unicode=text/unicode |
| [text/fields](../../library/packages/text/fields/package.hap) | backslash civil decimal delimited framing lists pairs quoted token | unicode=text/unicode |
| [text/formatting](../../library/packages/text/formatting/package.hap) | - | boxes=core/boxes escaping=text/escaping math=math/numbers unicode=text/unicode |
| [text/language](../../library/packages/text/language/package.hap) | - | algorithms=core/algorithms boxes=core/boxes formatting=text/formatting lex=text/fields unicode=text/unicode |
| [text/layout](../../library/packages/text/layout/package.hap) | - | boxes=core/boxes unicode=text/unicode |
| [text/parsing](../../library/packages/text/parsing/package.hap) | - | boxes=core/boxes unicode=text/unicode |
| [text/patterns](../../library/packages/text/patterns/package.hap) | regexp wildcard | math=math/numbers unicode=text/unicode |
| [text/unicode](../../library/packages/text/unicode/package.hap) | ascii category cellwidth cluster expansion idna keys validated | boxes=core/boxes |

### Time

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [time/civil](../../library/packages/time/civil/package.hap) | abbreviations gregorian | algorithms=core/algorithms lex=text/fields unicode=text/unicode |
| [time/clock](../../library/packages/time/clock/package.hap) | filetime intervals | dates=time/civil lex=text/fields unicode=text/unicode |
| [time/internet](../../library/packages/time/internet/package.hap) | - | dates=time/civil lex=text/fields unicode=text/unicode |
| [time/zones](../../library/packages/time/zones/package.hap) | - | binary=core/bytes dates=time/civil unicode=text/unicode |

### UI

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [ui/charts](../../library/packages/ui/charts/package.hap) | chartscale | arrays=core/arrays math=math/numbers statistics=math/statistics |
| [ui/desktop](../../library/packages/ui/desktop/package.hap) | - | escaping=text/escaping unicode=text/unicode windowing=ui/windows |
| [ui/tui](../../library/packages/ui/tui/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes files=system/files lex=text/fields records=core/records terminals=system/terminal unicode=text/unicode |
| [ui/views](../../library/packages/ui/views/package.hap) | - | binary=core/bytes boxes=core/boxes charts=ui/charts dates=time/civil lex=text/fields processing=media/processing records=core/records tables=data/tables unicode=text/unicode validation=web/forms windowing=ui/windows wire=formats/json |
| [ui/windows](../../library/packages/ui/windows/package.hap) | snapshots windows | boxes=core/boxes layout=text/layout unicode=text/unicode |

### Web

| Package | Peers only | Direct imports |
| --- | --- | --- |
| [web/backend/api](../../library/packages/web/backend/api/package.hap) | apihooks registration | boxes=core/boxes clock=time/clock contracts=web/backend/contracts files=system/files httpbase=web/http/core httpfields=web/http/headers identity=security/identity lex=text/fields records=core/records refs=network/uri unicode=text/unicode validation=web/forms wire=formats/json |
| [web/backend/application](../../library/packages/web/backend/application/package.hap) | - | boxes=core/boxes endpoints=web/backend/api records=core/records |
| [web/backend/contracts](../../library/packages/web/backend/contracts/package.hap) | content gateway operations patterns representations screens | boxes=core/boxes lex=text/fields records=core/records refs=network/uri unicode=text/unicode validation=web/forms wire=formats/json |
| [web/backend/server](../../library/packages/web/backend/server/package.hap) | service | binary=core/bytes boxes=core/boxes contracts=web/backend/contracts lex=text/fields records=core/records unicode=text/unicode ws=web/websocket |
| [web/backend/sessions](../../library/packages/web/backend/sessions/package.hap) | - | hashing=core/hashing security=security/cryptography |
| [web/dav/calendar](../../library/packages/web/dav/calendar/package.hap) | - | dav=web/dav/core lex=text/fields records=core/records schedules=formats/organizer/calendar unicode=text/unicode xmlwire=formats/xml |
| [web/dav/contacts](../../library/packages/web/dav/contacts/package.hap) | - | cards=formats/organizer/cards dav=web/dav/core records=core/records schedules=formats/organizer/calendar xmlwire=formats/xml |
| [web/dav/core](../../library/packages/web/dav/core/package.hap) | davnames requests | addresses=network/addresses boxes=core/boxes httpfields=web/http/headers lex=text/fields records=core/records refs=network/uri unicode=text/unicode v1=web/http/v1 xmlwire=formats/xml |
| [web/discovery](../../library/packages/web/discovery/package.hap) | - | instants=time/internet language=text/language lex=text/fields refs=network/uri unicode=text/unicode |
| [web/events](../../library/packages/web/events/package.hap) | - | boxes=core/boxes flow=concurrency/streams httpbase=web/http/core lex=text/fields refs=network/uri unicode=text/unicode |
| [web/forms](../../library/packages/web/forms/package.hap) | binding | boxes=core/boxes records=core/records unicode=text/unicode values=formats/scalars |
| [web/graphql](../../library/packages/web/graphql/package.hap) | - | refs=network/uri unicode=text/unicode wire=formats/json |
| [web/http/auth](../../library/packages/web/http/auth/package.hap) | - | binary=core/bytes hashing=core/hashing httpfields=web/http/headers lex=text/fields unicode=text/unicode |
| [web/http/binary](../../library/packages/web/http/binary/package.hap) | - | binary=core/bytes boxes=core/boxes httpcontrol=web/http/control lex=text/fields net=network/quic records=core/records unicode=text/unicode |
| [web/http/compression](../../library/packages/web/http/compression/package.hap) | prefix | binary=core/bytes boxes=core/boxes lex=text/fields unicode=text/unicode |
| [web/http/content](../../library/packages/web/http/content/package.hap) | - | framing=messaging/lines httpfields=web/http/headers lex=text/fields refs=network/uri unicode=text/unicode wire=formats/json |
| [web/http/control](../../library/packages/web/http/control/package.hap) | pseudo | httpfields=web/http/headers lex=text/fields refs=network/uri unicode=text/unicode |
| [web/http/core](../../library/packages/web/http/core/package.hap) | visitors | httpfields=web/http/headers lex=text/fields wire=formats/json |
| [web/http/headers](../../library/packages/web/http/headers/package.hap) | headers parser semantics | dates=time/civil instants=time/internet lex=text/fields unicode=text/unicode |
| [web/http/metadata](../../library/packages/web/http/metadata/package.hap) | - | binary=core/bytes boxes=core/boxes dates=time/civil escaping=text/escaping httpfields=web/http/headers instants=time/internet language=text/language lex=text/fields records=core/records refs=network/uri structured=web/http/structured unicode=text/unicode |
| [web/http/oblivious](../../library/packages/web/http/oblivious/package.hap) | - | bhttp=web/http/binary binary=core/bytes boxes=core/boxes securehost=security/host security=security/cryptography |
| [web/http/priority](../../library/packages/web/http/priority/package.hap) | - | binary=core/bytes net=network/quic records=core/records structured=web/http/structured unicode=text/unicode v2=web/http/v2 v3=web/http/v3 |
| [web/http/signatures](../../library/packages/web/http/signatures/package.hap) | - | binary=core/bytes boxes=core/boxes escaping=text/escaping hashing=core/hashing lex=text/fields records=core/records refs=network/uri security=security/cryptography structured=web/http/structured unicode=text/unicode |
| [web/http/state](../../library/packages/web/http/state/package.hap) | - | httpfields=web/http/headers lex=text/fields records=core/records unicode=text/unicode |
| [web/http/structured](../../library/packages/web/http/structured/package.hap) | lexical members | binary=core/bytes boxes=core/boxes escaping=text/escaping lex=text/fields unicode=text/unicode |
| [web/http/v1](../../library/packages/web/http/v1/package.hap) | status | httpfields=web/http/headers lex=text/fields records=core/records refs=network/uri unicode=text/unicode |
| [web/http/v2](../../library/packages/web/http/v2/package.hap) | - | async=concurrency/tasks binary=core/bytes boxes=core/boxes files=system/files httpcontrol=web/http/control lex=text/fields packing=web/http/compression records=core/records sockets=network/transport unicode=text/unicode |
| [web/http/v3](../../library/packages/web/http/v3/package.hap) | - | binary=core/bytes httpcontrol=web/http/control lex=text/fields net=network/quic packing=web/http/compression records=core/records unicode=text/unicode |
| [web/site](../../library/packages/web/site/package.hap) | - | binary=core/bytes contracts=web/backend/contracts escaping=text/escaping rasters=media/images unicode=text/unicode validation=web/forms |
| [web/websocket](../../library/packages/web/websocket/package.hap) | framing | binary=core/bytes boxes=core/boxes deflation=compression/deflate httpcontrol=web/http/control httpfields=web/http/headers lex=text/fields refs=network/uri unicode=text/unicode |

<!-- /stdlib:packages -->

## When adding a dependency

1. Choose the narrowest owner that already defines the rule. For example, the real database and the storage fixture both use [the relational schema](../../library/packages/storage/relational/schema.hap). The schema belongs with storage.
2. Use `here` for a sibling. To share across packages, expose just the needed module, map an alias to the package name in the consumer's `needs` and call through that alias. Give each direction of reuse a single owner.
3. Build the toolchain. `hapanta standard --packages` checks identities, dependency edges and cycles even in unused parts of the manifest graph. Without a filter it checks every package. A filter accepts a public module, a member or an identity such as `hapanta/core/records`.
4. Use `hapanta standard --used` and `hapanta standard --bindings` to check what a client actually selects. A manifest dependency grants no filesystem, network or other host authority.

Run `hapanta run tools/publisher --grant argv --grant stdout --grant files=read:. --grant "spawn=$((Get-Command hapanta).Source)" -- -impact "$PWD" std.formats.xml` in a checkout to see the callers and dependencies of a package. Read [how to add a package](maintainers/layout.md) before changing an import. <!-- checkout -->

The [catalog checks](maintainers/checks.md) verify this index, identify unused imports and check reachability across private modules. <!-- checkout -->
