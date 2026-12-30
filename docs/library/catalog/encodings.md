# Encoding, compression and media contracts

[Library](../README.md) · [Catalog](README.md) · [Encodings and identifiers](../guides/formats/encodings.md) · [Java properties](../guides/formats/properties.md) · [Compression](../guides/compression/codecs.md)

[Media formats](../guides/media/formats.md) · [Pixels and image processing](../guides/media/pixels.md) · [Audio, video and graphics](../guides/media/audiovisual.md)

[SRTP and SRTCP](../guides/network/telephony.md#protect-media-and-control-separately) use distinct directional keys, packet indices and replay windows. The caller retains the new state on success. A rejected packet never advances receiver state.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| text.encoding.operations | text/codecs | B | bytes.fixed | pure | Encode Decode |
| text.utf8.codec | text/codecs | B | text.units | pure | Valid |
| text.utf16.codec | text/codecs | B | bytes.fixed | pure | Encode Decode EncodeBig EncodeLittle DecodeBig DecodeLittle |
| media.qoi.codec | media/images | B | bytes.fixed | pure | Parse Encode Decode DecodeWithin |
| media.bmp.codec | media/images | B | bytes.fixed | pure | Parse Encode Decode DecodeWithin |
| media.png.codec | media/images | B | bytes.fixed compress.zlib.codec | pure | Parse Encode Decode DecodeWithin |
| media.gif.codec | media/images | B | bytes.fixed | pure | Parse Encode Decode DecodeWithin |
| media.tiff.codec | media/images | B | bytes.fixed compress.zlib.codec | pure | Parse Encode Decode DecodeWithin |
| media.jpeg.codec | media/images | B | bytes.fixed | pure | Parse Encode Decode DecodeWithin |
| media.avif.codec | media/images | B | bytes.fixed | pure | Parse Encode Decode DecodeWithin Pack |
| media.heif.codec | media/images | B | bytes.fixed | pure | Parse Pack Decode DecodeWithin |
| media.jxl.codec | media/images | B | bytes.fixed | pure | Parse Pack |
| media.svg.read | media/vector | B | bytes.base math.number.convert text.units formats.xml.document formats.xml.query | pure | Parse |
| media.svg.write | media/vector | B | bytes.base text.show formats.xml.write | pure | Write |
| media.svg.render | media/vector | B | graphics.canvas.pixels math.number.convert | pure | RenderWithin |
| media.webp.codec | media/images | B | - | pure | Parse Encode Decode DecodeWithin Write |
| image.pixels | media/images | B | - | pure | Pixels FromPixels Metadata |
| image.transform.pixels | media/processing | B | - | pure | Resize Rotate Crop Flip Affine |
| image.filter.pixels | media/processing | B | - | pure | Convolve Blur Sharpen Edges |
| image.compose.pixels | media/processing | B | - | pure | Over Mask Composite |
| image.color.pixels | media/processing | B | - | pure | ToHsv FromHsv ToHsl FromHsl ToXyz FromXyz ToLab FromLab Convert |
| image.histogram.pixels | media/processing | B | - | pure | Count Equalize Contrast |
| image.morphology.pixels | media/processing | B | - | pure | Erode Dilate Open Close |
| image.features.pixels | media/processing | B | - | pure | Components Corners |
| media.ppm.codec | media/portable | B | bytes.fixed text.show text.units | pure | Encode Decode DecodeWithin |
| media.pgm.codec | media/portable | B | bytes.fixed text.show text.units | pure | Encode Decode DecodeWithin |
| media.pbm.codec | media/portable | B | bytes.fixed text.show text.units | pure | Encode Decode DecodeWithin |
| media.ico.codec | media/portable | B | bytes.fixed media.png.codec | pure | Encode Decode DecodeWithin |
| media.cur.codec | media/portable | B | bytes.fixed media.png.codec | pure | Encode Decode DecodeWithin |
| media.dds.codec | media/textures | B | bytes.fixed | pure | Encode Decode DecodeWithin |
| media.ktx.codec | media/textures | B | bytes.fixed text.units | pure | Encode Decode DecodeWithin |
| media.ktx2.codec | media/textures | B | bytes.fixed text.units | pure | Encode Decode DecodeWithin |
| media.exr.codec | media/scientific | B | bytes.fixed text.units | pure | Encode Decode DecodeWithin |
| media.hdr.codec | media/scientific | B | bytes.fixed text.show text.units | pure | Encode Decode DecodeWithin |
| media.fits.codec | media/scientific | B | bytes.fixed text.show text.units | pure | Encode Decode DecodeWithin |
| media.flac.codec | media/audio | B | bytes.fixed | pure | Parse Encode Decode DecodeWithin |
| media.audio.processing | media/audio | B | bytes.fixed | pure | Mix Normalize Resample Echo |
| media.audio.decode | media/audio | B | - | pure | DecodeWithin |
| media.wav.codec | media/audio | B | bytes.fixed | pure | Encode Decode |
| media.aiff.codec | media/audio | B | bytes.fixed | pure | Encode Decode |
| media.mp3.codec | media/audio | B | - | pure | Frame |
| media.aac.codec | media/audio | B | - | pure | Frame |
| media.vorbis.codec | media/containers/ogg | B | media.ogg.codec | pure | Demux |
| media.exif.codec | media/images | B | bytes.fixed | pure | Parse |
| media.movie.codec | media/containers/iso | B | bytes.fixed | pure | Parse |
| media.avi.codec | media/containers/transport | B | bytes.fixed | pure | Parse |
| media.mpegts.codec | media/containers/transport | B | bytes.fixed | pure | Packet Encode |
| media.id3.codec | media/metadata | B | bytes.fixed | pure | Parse |
| media.xmp.codec | media/metadata | B | formats.xml.query | pure | Parse |
| media.video.units | media/video | B | bytes.fixed | pure | AnnexB Av1 Vp9 |
| media.video.decode | media/video | B | - | pure | DecodeWithin |
| media.capture.camera | media/devices | C | - | camera | Camera |
| media.capture.screen | media/devices | C | - | screen | Screen |
| media.devices.microphone | media/devices | C | task.using | microphone | WithMicrophone |
| media.devices.speakers | media/devices | C | task.using | speakers | WithSpeakers |
| graphics.camera.codec | graphics/geometry | B | math.geometry.vectors | pure | LookAt Perspective Project |
| graphics.mesh.simplification | graphics/geometry | B | graphics.mesh.geometry | pure | Simplify |
| graphics.mesh.geometry | graphics/geometry | B | - | pure | Create Triangles |
| graphics.canvas.pixels | graphics/drawing | B | - | pure | Create Rectangle Circle Gradient |
| graphics.canvas.paths | graphics/drawing | B | graphics.vector.codec | pure | Line Path |
| graphics.vector.codec | graphics/drawing | B | - | pure | Bezier Fill Stroke |
| graphics.shader.kernels | graphics/drawing | B | - | pure | Invert SwapRB |
| graphics.shader.fragment | graphics/drawing | B | graphics.shader.kernels bytes.base text.words text.units math.number.convert | pure | Compile Apply |
| graphics.texture.codec | graphics/drawing | B | - | pure | Create Sample |
| graphics.render.codec | graphics/drawing | B | graphics.canvas.pixels graphics.mesh.geometry graphics.shader.fragment | pure | Target Draw |
| graphics.font.codec | graphics/fonts | B | bytes.fixed text.units | pure | Load Shape |
| graphics.font.installed | graphics/fonts | C | text.units | system | Lookup |
| graphics.font.tables | graphics/fonts | B | bytes.fixed math.number.convert text.utf16.codec | pure | Inspect Metrics Glyphs Advances Coverage Embedding Subset Fallback |
| graphics.layout.geometry | graphics/layout | B | - | pure | Paginate Columns Table Flow |
| media.gltf.codec | media/models | B | formats.json.interchange bytes.fixed | pure | Parse Pack |
| media.obj.codec | media/models | B | graphics.mesh.geometry text.fields text.words math.number.parse | pure | Parse |
| media.opus.codec | media/audio | B | - | pure | Parse Pack Encode EncodePackets Decode DecodePackets |
| media.ambisonics.codec | media/audio | B | bytes.fixed | pure | Layout Acn Component Mapping Demix |
| media.ogg.codec | media/containers/ogg | B | text.units media.opus.codec media.ambisonics.codec | pure | Read Page Encode Decode Packets MediaType OpusHead ReadOpusHead OpusTags ReadOpusTags MuxOpus DemuxOpus |
| media.ebml.codec | media/containers/matroska | B | - | pure | Vint ReadVint Read Element Encode Decode Unsigned Integer |
| media.matroska.codec | media/containers/matroska | B | math.number.convert text.units media.ebml.codec | pure | Parse Decode Encode Block ReadBlock |
| compress.stream | compression/streams | B | compress.brotli.codec compress.sharedbrotli.codec compress.deflate.codec compress.zlib.codec compress.gzip.codec compress.zstd.codec compress.lz4.block compress.snappy.block compress.lzma.codec compress.xz.codec compress.bzip2.codec | pure | Start Feed Finish |
| compress.bzip2.codec | compression/bzip2 | B | - | pure | Encode DecodeWithin |
| compress.lz4.block | compression/blocks | B | - | pure | Encode DecodeWithin |
| compress.lz4.frame | compression/blocks | B | compress.lz4.block bytes.hash.operations | pure | EncodeFrame DecodeFrameWithin |
| compress.snappy.block | compression/blocks | B | - | pure | Encode DecodeWithin |
| compress.lzma.codec | compression/lzma | B | - | pure | Encode DecodeWithin EncodeChunks DecodeChunksWithin |
| compress.xz.codec | compression/lzma | B | compress.lzma.codec | pure | Encode DecodeWithin |
| compress.deflate.codec | compression/deflate | B | - | pure | Encode Decode DecodeWithin EncodeWith DecodeWith DecodeWithWithin |
| compress.zlib.codec | compression/deflate | B | compress.deflate.codec | pure | Encode Decode DecodeWithin EncodeWith DecodeWith DecodeWithWithin |
| compress.gzip.codec | compression/deflate | B | compress.deflate.codec | pure | Encode Decode DecodeWithin |
| compress.zstd.codec | compression/zstandard | B | - | pure | Encode Decode DecodeWithin EncodeWith DecodeWith DecodeWithWithin |
| compress.brotli.codec | compression/brotli | B | - | pure | Encode Decode DecodeWithin |
| compress.sharedbrotli.codec | compression/brotli | B | compress.brotli.codec | pure | Encode Decode DecodeWithin EncodeDictionary DecodeDictionary Frame Unframe |
| encoding.base32.codec | formats/encoding | B | math.number.convert text.units | pure | Encode Decode EncodeHex DecodeHex |
| encoding.punycode.codec | formats/encoding | B | math.number.convert text.units | pure | Encode Decode |
| data.uuid.value | data/identifiers | B | bytes.base bytes.fixed math.number.convert text.units | pure | Parse Format Version Variant V1 V3 V4 V5 V6 V7 V8 Timestamp |
| data.uuid.random | data/identifiers | D | data.uuid.value crypto.entropy.bytes | entropy | NewV4 NewV7 |
| uri.iri.reference | network/uri | B | uri.reference uri.parts bytes.base text.units | pure | Parse Render ToUri FromUri Resolve |
| uri.urn.name | network/uri | B | uri.reference text.units | pure | Parse Render Equivalent |
| uri.template.expand | network/uri | D | uri.parts text.units text.join text.search bytes.base | pure | Expand |
| text.collation.order | text/language | D | text.locale.tag text.units text.unicode | pure | Compare Sort |
| text.transliterate.rules | text/language | B | text.units text.join | pure | Map |
| text.transliterate.latin | text/language | D | text.units text.join text.case text.title | pure | Latin |
| text.locale.display | text/language | D | text.locale.tag text.format.display text.units text.search text.join | pure | Number Currency Date |
| text.locale.plural | text/language | D | text.locale.tag | pure | Plural |
| text.locale.parse | text/language | D | text.units text.join text.search | pure | Parse |
| text.locale.tag | text/language | D | text.locale.parse text.units text.join text.search | pure | Format Canonicalize |
| formats.properties.file | formats/properties | B | bytes.base text.utf16.codec math.number.convert text.units text.join text.search | pure | Parse Decode DecodeLatin1 Format Encode EncodeLatin1 Lookup Merge |

## UUIDs in network order

`std.data.uuid` belongs to `data/identifiers`. Its binary representation is a 16-octet vector in [RFC 9562](https://www.rfc-editor.org/rfc/rfc9562.html) network order. `Parse` accepts 36 ASCII characters in the hexadecimal 8-4-4-4-12 layout, including mixed case, Nil and Max. Extra whitespace, braces, prefixes and misplaced separators return `⟨invalid: ⟨⟩⟩`. `Format` emits lowercase. `Version` extracts the high nibble of octet 6. `Variant` classifies octet 8 as `ncs`, `ietf`, `microsoft` or `reserved` in ascending prefix order.

| Constructor | Required inputs | Result policy |
| --- | --- | --- |
| `V1`, `V6` | Exact Gregorian `ticks` in 100 ns units below 2⁶⁰, `sequence` below 2¹⁴ and six `node` bytes | Both counts are nonnegative. V6 places high time bits first. |
| `V3`, `V5` | A 16-byte namespace on the left and caller-canonicalized name bytes on the right | Deterministic name identity. The existing name digest primitive processes exactly those bytes. |
| `V4`, `V8` | 16 bytes | Preserve all 122 bits outside the version and variant. The caller supplies randomness or application data. |
| `V7` | Nonnegative Unix milliseconds below 2⁴⁸ and ten random bytes | Preserve 74 random bits. Equal millisecond timestamps have no ordering guarantee. |
| `NewV4`, `NewV7` | An entropy grant and respectively unit or Unix milliseconds | Request 16 or ten bytes once. Reject invalid milliseconds before requesting entropy. No clock read, saved state or retry. |

These constructors and `Parse` return `⟨uuid: bytes⟩` or `invalid` for invalid lengths or ranges. Provider failures propagate. `Timestamp` requires the IETF variant and returns `ticks` for V1 or V6 and `milliseconds` for V7. All other layouts return `invalid`. Inspectors require exactly 16 bytes. Work and storage are bounded by the fixed representation apart from parsing the input text and processing a variable-length name, both linear in input bytes. Bound external names before construction.

The [identifier cases](../../../library/tests/cases/data/identifiers.hap) cover the RFC examples and [archive cases](../../../library/tests/cases/data/archive.hap) exercise invalid inputs and maximum clocks. <!-- checkout -->

## Example · Distinguish an empty setting from a missing key

```hapanta
"Only absence selects a fallback" ⊨
    ⟨properties: settings⟩ ↞ std.formats.properties.Parse "optional=\n"
    (settings std.formats.properties.Lookup "optional") ≡ ⟨found: ""⟩
    (settings std.formats.properties.Lookup "unset") ≡ ⟨absent: ⟨⟩⟩
```

## Legacy text conversion

The [encoding profiles](../guides/text/languages.md#convert-legacy-encodings) select a fixed character mapping by exact name. Decoding failures identify bytes and encoding failures identify scalars. There is no implicit fallback or replacement character.

## Lossless WebP literals

`std.media.webp.Encode` and `std.media.webp.DecodeWithin` share VP8L literal coding for straight RGBA. The writer emits one prefix group without a transform or cache. The reader also supports one-bit channels with two symbols. It validates RIFF framing, dimensions, the pixel budget and the required sample bits before reconstructing a still image or each animation rectangle. Other modes can return `unavailable` when the Windows decoder is absent. See the [WebP guide](../guides/media/formats.md#webp).
## Raster drawing

[Paths and paint](../guides/media/audiovisual.md#paths-and-paint) use device-space
clips and brush coordinates. Each painted or clipping path accepts up to 8,192
vertices after subdivision and 33,554,432 edge tests over its visible bounds.
Invalid input returns `invalid` and excessive work returns `limit`.
[Pixel programs](../guides/media/audiovisual.md#pixel-programs) apply bounded integer operations to the original texture. They round to nearest with ties upward.

## Font data and page geometry

[Font inspection](../guides/media/audiovisual.md#inspect-and-subset-private-fonts) takes an in-memory OpenType face and reads horizontal metrics in font units. Unicode mapping and ordered fallback use zero for an absent glyph. TrueType subsetting respects embedding flags and retains composite dependencies. The host loading and shaping operations take a separate private font handle.

[Page geometry](../guides/formats/publishing.md#lay-out-text-and-pages) uses integral caller-defined distances. Column widths conserve the available span. Table and flow operations place measured values. Pagination returns a minimum-cost plan with half-open ranges or an index identifying a failed constraint.
