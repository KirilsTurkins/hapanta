# Audio, video and graphics

[Library](../../README.md) · [Guides](../README.md) · [std.media](../../modules.md#media) · [Media packages](../../packages.md#media)

Media operations consume positional byte vectors. File access is separate. Use
`std.io.fs.ReadBytes` with an input budget and `std.io.fs.ReplaceBytes` for publication.
A successful operation returns a record such as `⟨audio: sound⟩`. Match that tag
before using its contents. Malformed input, a format outside the supported
profile and exhausted budgets can give `invalid`, `unsupported` and `limit`.
The native reader can also return `unavailable` for a rejected source or missing
Windows component.

[Image and packet formats](formats.md) · [Host grants](../application/host.md#grant-reference) · [PCM](#pcm-files-and-processing) · [Movie tracks](#compressed-streams-and-movies) · [Metadata](#metadata) · [Devices](#devices) · [Drawing](#drawing-and-rendering) · [Models](#models)

## PCM files and processing

`std.media.wav` and `std.media.aiff` expose `Encode sound` and `Decode bytes`.
Both accept the same sound record as FLAC. The `pcm` vector stores interleaved,
signed, little-endian samples. The WAV writer and reader translate unsigned
8-bit samples. AIFF swaps whole sample words and checks the extended rate,
frame count and sound-data offset. The integer profiles support 8, 16, 24 and
32 bits, 1–32 channels, integral rates of 1–768000 Hz and up to 64 MiB of
sample data. The frame stride is `channels × (bits ÷ 8)` bytes. Partial
frames fail even on a same-rate conversion. A WAV `fmt ` chunk holds
16 bytes of PCM fields or a [WAVEFORMATEX](https://learn.microsoft.com/en-us/windows/win32/api/mmreg/ns-mmreg-waveformatex)
header whose extra byte count matches the remaining chunk length.
Compressed WAV and AIFC are outside these profiles.

```hapanta
"Convert a short mono track and double the sample rate" ⊨
    input ← ⟨rate: 8000, channels: 1, bits: 16, pcm: 0u8‿0u8‿100u8‿0u8⟩
    wave ← (std.media.wav.Encode input).bytes
    sound ← (std.media.wav.Decode wave).audio
    sound ≡ (8000 std.media.audio.Resample sound).audio
    louder ← (1000 std.media.audio.Normalize sound).audio
    output ← (16000 std.media.audio.Resample louder).audio
    8 = ≢ output.pcm
    (std.media.aiff.Decode (std.media.aiff.Encode output).bytes).audio ≡ output
```

All four processing operations work on PCM16 and return `audio`.

| Expression under `std.media.audio` | Rule |
| --- | --- |
| `first Mix second` | Match rate, channel count and length. Saturate the signed sum. |
| `peak Normalize sound` | Apply one gain across channels. Keep silence unchanged. Peak is 0–32767. |
| `rate Resample sound` | Interpolate channels independently, round the frame count up and hold the final frame. Downsampling has no antialias filter. |
| `effect Echo sound` | Add one delayed copy, preserving length. Supply positive `frames` and signed `gain` in units of 1/32768. |

## Compressed streams and movies

Use `byteLimit std.media.audio.DecodeWithin bytes` for PCM16 or
`pixelLimit std.media.video.DecodeWithin bytes` for a boxed `frames` vector.
Each video frame contains a packed RGBA8 `image` and a `timestamp` in 100 ns
units. The budget covers the whole selected track. Input and PCM output are
limited to 64 MiB each. Video is limited to 16,777,216 pixels overall and
4,096 frames. The first matching track is selected. Dimensions describe the
decoded RGB surface. A decoder can pad a 1×1 picture to 2×2. All four pixels
count against the budget. The reader accepts updated stride metadata and
rejects changes to frame dimensions or audio layout within a track.

These decoders use the Windows Media Foundation source reader and its available
[media formats](https://learn.microsoft.com/en-us/windows/win32/medfound/supported-media-formats-in-media-foundation).
Container recognition and a compatible decoder are both required. Do not infer
Vorbis, HEVC, AV1 or VP9 decoding support from successful header inspection.
There is no compressed-track encoder. The following in-memory readers run
independently of installed decoders.

| Entry under `std.media` | Input and output |
| --- | --- |
| `mp3.Frame` | One MPEG Layer III frame. Read `frame.used`, `rate`, `samples`, `channels` and `bitrate`. Skip ID3 separately. Free bitrate is unsupported. |
| `aac.Frame` | One single-block ADTS frame. Read `frame.payload`, `used`, `rate`, `configuration` and `objectType`. CRC bytes are skipped. |
| `vorbis.Demux` | A complete single-stream Ogg file. Return identification fields, comment and setup packets and boxed audio packets. The reader checks [Vorbis comment](https://xiph.org/vorbis/doc/Vorbis_I_spec.html) lengths and framing. The setup codebooks remain opaque. |
| `movie.Parse` | MP4 or QuickTime MOV. Read `info.brand`, time `scale`, `duration`, boxed track `handlers` and top-level box ranges. |
| `avi.Parse` | Read a RIFF AVI main header and the tagged chunks in the `movi` list. Nested record lists stay opaque. |
| `mpegts.Packet` | Split one clear 188-byte packet into `pid`, `start`, `counter` and `payload`. Use `spec mpegts.Encode payload` with 1–184 payload bytes to write it. |
| `"h264" video.AnnexB bytes` or `"h265" video.AnnexB bytes` | Return boxed `units` with NAL headers and original escaped payloads. See `std.media.rtp` for packetization. |
| `video.Av1` | Read one length-delimited low-overhead OBU, its layer IDs, payload and consumed byte count. |
| `video.Vp9` | Validate the frame markers and split an optional superframe index into boxed encoded frames. |

### Metadata

- `std.media.exif.Parse` accepts the JPEG APP1 payload beginning with the
  six-byte Exif signature. Read `info.orientation` and boxed first-directory
  fields. Each field keeps the original byte order. Nested directories remain
  offsets.
- `std.media.xmp.Parse` accepts XML bytes. Read `descriptions` as XML nodes
  and query attributes by namespace with `std.formats.xml.Attribute`.
- [`std.media.id3.Parse`](../../../../library/packages/media/metadata/id3.hap) reads untransformed v2.3 and v2.4 tags with up to 4,096 frames. Use `tag.used` to skip the entire tag, including padding. The boxed frames preserve four-character IDs and raw payloads, including text encoding bytes. Nonzero tag or frame format flags return `unsupported`. Reserved frame status bits, invalid frame lengths and nonzero padding return `invalid`.

## Devices

Device calls are explicit requests. Grant only the direction or source the
application needs. No grant is required to transform in-memory PCM or pixels.

| Grant | Request | Result |
| --- | --- | --- |
| `microphone` | `⎕ env.microphone std.media.devices.WithMicrophone spec` | Callback receives a `read` verb taking a frame count and returning `bytes`. |
| `speakers` | `⎕ env.speakers std.media.devices.WithSpeakers spec` | Callback receives a `write` verb taking PCM bytes and returning `written`. |
| `camera` | `⎕ env.camera std.media.capture.Camera pixelLimit` | One RGBA8 image from the first camera. |
| `screen` | `⎕ env.screen std.media.capture.Screen rect` | One primary-display image. Supply `x`, `y`, `width` and `height` in pixels. |

Audio `spec` supplies integral `rate` (8000–192000), `channels` (1 or 2) and `run`.
Bind the callback verb locally, then perform it with `⎕`. Use nonempty whole
PCM16 frames and request at most one second per block. The Windows adapter
waits for each block to complete. It closes the device at scope exit. Device
availability and privacy permissions still apply. The [capture operations](../../../../library/packages/media/devices/capture.hap) accept a camera budget of 1 through 16,777,216 pixels or a screen rectangle of at most that area. Screen coordinates must be nonnegative and both dimensions must be positive. Use integers for the camera budget and all rectangle fields. Camera acquisition is synchronous.

[Device fixture](../../../../library/tests/fixtures/media/peripherals.hap) <!-- checkout -->

The device fixture passes input, output and capture verbs to one recorder. Its memory provider
checks sample order and byte counts. The host run deliberately gives the
recorder a playback-only slot and requires `denied` before the callback.
A separate off-display request checks the host bounds without reading pixels.
Successful hardware acquisition depends on the machine and privacy settings.

## Drawing and rendering

The `std.graphics` family operates on the same row-major straight-alpha
`⟨width, height, rgba⟩` images as the media codecs. The origin is at the
upper left. Drawing returns a new `image` and replaces covered colors.

```hapanta
"Draw and sample a diagonal" ⊨
    black ← 0u8‿0u8‿0u8‿255u8
    red ← 255u8‿0u8‿0u8‿255u8
    image ← (std.graphics.canvas.Create ⟨width: 4, height: 4, color: black⟩).image
    line ← ⟨from: 0‿0, to: 3‿3, width: 1, color: red⟩
    result ← (image std.graphics.canvas.Line line).image
    tex ← (std.graphics.texture.Create ⟨image: result, filter: "nearest"⟩).texture
    (tex std.graphics.texture.Sample 0‿0).color ≡ red
    corners ← [0‿0 ⋄ 65535‿0]
    (tex std.graphics.texture.Sample corners).color ≡ [red ⋄ black]
```

- `canvas.Rectangle` takes `x, y, width, height, color` and clips to the target.
  `steps vector.Bezier points` samples a cubic from four flat xy pairs. Use the
  resulting `points` with `image vector.Stroke ⟨points, width, color⟩` for
  round joins or `image vector.Fill ⟨points, color⟩` for an even-odd polygon.
  Coverage uses integer pixel centers. Paths are limited to 8,192 points
  and 33,554,432 point-pixel pairs.
- `texture.Sample` clamps both coordinates to 0–65535 across the image.
  Choose `"nearest"` or `"linear"` at creation. A pair returns one RGBA
  vector in `color`. Pass an integer matrix with two columns to get one
  row per pair, in input order.
- `font.Load bytes` takes a single in-memory TrueType or OpenType face.
  Pass the returned `font` to `face font.Shape ⟨text, size, rtl⟩` for one run.
  Read `run.glyphs` for IDs, advances and offsets in 1/64 pixel units and
  `run.clusters` for UTF-16 to glyph indices. This uses DirectWrite without
  installing the font. For document metrics and fallback use the pure inspector below.
- `mesh.Create` checks flat xyz positions and zero-based triangle indices.
  `mesh.Triangles` gathers one row of nine coordinates per triangle.
  `camera.LookAt ⟨eye, target, up⟩` and
  `camera.Perspective ⟨near, far, focal, aspect⟩` build right-handed binary64
  matrices. Multiply projection by view with `+.×`, then use
  `matrix camera.Project point` to get normalized coordinates. Convert to
  integer screen coordinates before software drawing. For several points,
  supply a binary64 matrix of xyz rows in one call. The `point` result
  has the same shape. A zero homogeneous divisor rejects the whole batch.
- `canvas.Path` transforms points with `a‿b‿c‿d‿tx‿ty` before filling or
  stroking. A device-space `clip` rectangle restricts writes. Use
  `composite: "over"` for source-over blending.
- `shader.Invert` and `shader.SwapRB` accept one four-byte RGBA cell or a
  frame of cells. Both preserve alpha and use GPU-marked Hapanta equations
  with a CPU implementation.
- `shader.Compile` checks 1–64 words and returns a program. Use
  `program shader.Apply color` for a single RGBA8 value. Apply the same program
  to `⟨image, uniforms⟩` to return a whole image. See [pixel programs](#pixel-programs).
- `render.Target` accepts the canvas creation record and adds a depth
  buffer. `target render.Draw ⟨mesh, shader, color⟩` rasterizes integer screen
  triangles using the supplied flat color and shader. Smaller interpolated
  depth wins. Equal depth keeps the earlier sample. The renderer skips
  degenerate triangles and clips each sample box to the viewport.
  Scanline endpoints and starting depths can use a local GPU or the CPU.
  Rows allocate samples only between their endpoints. Depth comparisons
  retain exact arithmetic.

### Paths and paint

Give `std.graphics.canvas.Path` a flat `points` vector for a polygon or a
boxed `commands` vector for curves and multiple contours. Start each contour
with `move`. Follow it with `line` (endpoint), `quad` (control and endpoint)
or `cubic` (two controls and endpoint). A `close` command connects a stroke
back to its starting point. Start a new contour after closing.

```hapanta
"Fill a curve and preserve the background outside its clip" ⊨
    base ← ⟨width: 8, height: 6, color: 255u8‿255u8‿255u8‿255u8⟩
    ⟨image: paper⟩ ↞ std.graphics.canvas.Create base
    curve ← (⊂ ⟨move: 0‿4⟩)‿(⊂ ⟨quad: 4‿¯4‿8‿4⟩)‿(⊂ ⟨close: ⟨⟩⟩)
    clip ← ⟨x: 2, y: 1, width: 4, height: 3⟩
    paint ← ⟨color: 24u8‿92u8‿176u8‿255u8, commands: curve, clip: clip⟩
    ⟨image: layer⟩ ↞ paper std.graphics.canvas.Path paint
    layer.rgba[108…112] ≡ paint.color
    layer.rgba[96…100] ≡ base.color
```

- Fills close all contours. Set `rule` to `"evenOdd"` (default) or `"nonzero"`.
  Use `fill: false` and a positive `width` to stroke instead. Each curve uses
  `steps` equal parameter intervals, default 16, from 1 through 4,096.
- The optional `transform` is `a‿b‿c‿d‿tx‿ty`. It maps x to `(a × x) + (c × y) + tx`
  and y to `(b × x) + (d × y) + ty`. Supply integers or exact rationals. A stroke's
  width stays in device pixels. Samples use integer pixel centers.
- Specify a `color` or a full-size RGBA8 `brush`. A gradient or a shader output
  can serve as the brush. The clip can be a rectangle, a path with its own
  transform, or `⟨mask: flags⟩` with one Boolean per pixel shaped height by
  width. Clips apply in device coordinates.
- Set `opacity` to an exact number from 0 to 1 to scale the source alpha.
  The default `composite` mode `"copy"` replaces affected pixels. Other modes
  are `clear`, `over`, `sourceIn`, `sourceOut`, `sourceAtop`, `destinationOver`,
  `destinationIn`, `destinationOut`, `destinationAtop`, `xor`, `multiply`,
  `screen`, `darken` and `lighten`. Porter-Duff weights use straight-alpha
  inputs. The result is rounded once, after compositing.

### Pixel programs

Supply a pure Hapanta verb in `kernel` for a custom transform. It receives
a `height‿width‿4` byte frame once and must return the same shape and
element type. A single input color is a 1 by 1 frame. A verb with a
`u8[4]` cell signature maps over every pixel. A whole-frame verb can also
work across pixels. Capture parameters in the verb. The optional `▦`
mark lets the compiler choose a device for supported operations.

```hapanta
▦ Poster rgba∷u8[4] ← rgba[1‿2‿0‿3] ∧∵ 248u8‿252u8‿248u8‿255u8

"Rotate and quantize channels with a Hapanta kernel" ⊨
    input ← 47u8‿180u8‿141u8‿63u8
    ⟨color: result⟩ ↞ ⟨kernel: Poster⟩ std.graphics.shader.Apply input
    result ≡ 176u8‿140u8‿40u8‿63u8
```

Use `Compile` for a bounded program supplied as text. Use only a single
program representation per call. The uniform buffer belongs to word
programs. A bad result shape or element type returns `⟨invalid: ⟨⟩⟩`.
A fault inside a caller's verb propagates as a Hapanta fault. Work
inside that verb is outside the word program's instruction budget.

Each pixel starts with its own source color on the stack. Leave one color.
The top operand is on the right, so `input swap sub` subtracts the old
top from a fresh read of the source pixel. All reads see the original image.
The following program keeps the red and green channels of the original
pixel and averages its blue and alpha with the pixel to its right.

```hapanta
"Blend selected channels with a neighboring pixel" ⊨
    red ← 255u8‿0u8‿0u8‿255u8
    blue ← 0u8‿0u8‿255u8‿255u8
    source ← ⟨width: 2, height: 1, rgba: (red , blue)⟩
    ⟨shader: program⟩ ↞ std.graphics.shader.Compile "east u0 mix"
    job ← ⟨image: source, uniforms: 0u8‿0u8‿128u8‿128u8⟩
    ⟨image: output⟩ ↞ program std.graphics.shader.Apply job
    output.rgba ≡ 255u8‿0u8‿128u8‿255u8 , blue
```

| Words | Effect |
| --- | --- |
| `dup swap drop` | Copy the top, exchange two colors or discard the top. |
| `#rrggbbaa`, `u0` through `u7` | Push a hex literal or one color from an optional packed RGBA8 uniform vector. Supply all slots through the highest used index. |
| `input north east south west` | Read the current pixel or a neighbor. Clamp reads at image edges. |
| `uv sample` | Push the pixel's normalized xy coordinates in R and G with B zero and A 255. `sample` replaces a color with the nearest pixel addressed by its R and G channels. Coordinates are quantized to 256 levels per axis. |
| `bgra`, `rrra` and other four-letter swizzles | Rearrange or repeat RGBA lanes. |
| `invert luma` | Invert RGB or replace RGB with grayscale using weights 54, 183 and 19 divided by 256. Preserve alpha. |
| `add sub mul div min max avg absdiff` | Combine two colors lane by lane, including alpha. Products divide by 255, division scales by 255 and maps a zero denominator to zero. Round to nearest with ties upward, then clamp to bytes. |
| `and or xor` | Apply a bitwise operation to each pair of bytes, including alpha. |
| `lt gt eq` | Compare two colors per channel, returning 255 for true and 0 for false. |
| `mix select` | Given two colors and a mask on top, interpolate toward the second using the mask divided by 255, or choose the second for each nonzero mask channel. |

For example, `bgra #f8fcf8ff and` exchanges red and blue, keeps five bits
of red and blue and six bits of green, and preserves alpha. Use `u0 xor`
to pass a mask at run time. In `dup luma u0 mix` the four uniform bytes
control how much grayscale to blend into each channel.

The compiler can place channel masks, swizzles and arithmetic maps on the
GPU. The same program works on the CPU. Sampling, stack operations and
final rounding use the same rules in both placements.

[GPU execution](../../../implementation/gpu-graphics.md) · [Scanline rendering](../../../implementation/gpu-graphics.md#rasterization-and-scalable-frames) · [Packed masks](../../../implementation/gpu-graphics.md#packed-masks-and-arithmetic) <!-- checkout -->

The source is limited to 4,096 UTF-8 bytes. The evaluator accepts images up
to 4,194,304 pixels and at most 134,217,728 instructions across all pixels.

## Models

`std.media.obj.Parse` accepts text with position vertices and positive or
relative face indices. It triangulates convex polygons as a fan, returning
a graphics mesh. Supply position-only faces. Texture and normal indices
are unsupported.

`std.media.gltf.Parse` accepts glTF 2.0 JSON or GLB bytes. It returns a JSON
`root` and the unpadded binary `buffer` inside `model`. Navigate the document
with `std.formats.json.At`. `std.media.gltf.Pack ⟨json, buffer⟩` accepts the
original JSON bytes and binary payload. It checks the asset version and
embedded buffer length and writes aligned chunks. Scene evaluation, accessor
interpretation and fetching external resources are left to the caller.

## Find an installed font

With the [system grant](../application/host.md#grant-reference), request a family by its installed name. For example, `⟨bytes: data⟩ ↞ ⎕ env.system std.graphics.font.Lookup ⟨family: "Segoe UI", weight: 700⟩` reads the bold face. Pass `data` to `std.graphics.font.Inspect` for metrics and embedding rights or to `std.graphics.font.Load` for shaping. The lookup needs no filesystem grant.

Supply `family` as nonempty text of at most 1,024 UTF-8 bytes without a NUL. The optional integer `weight` ranges from 1 through 999 and defaults to 400. The optional flag `italic` defaults to `false`. DirectWrite matches family names case-insensitively. The face must have normal stretch and exactly the requested weight and style. Lookup never synthesizes a style, substitutes a nearby face or downloads fonts.

| Result | Meaning |
| --- | --- |
| `bytes` | Original bytes of a single local TrueType or OpenType face |
| `missing` | No matching family or exact face in the local collection |
| `invalid` | Invalid family, weight or italic setting |
| `limit` | The font file exceeds 32 MiB |
| `unsupported` | A collection or an unsupported font format |
| `unavailable` | The host could not query the collection or read the file |

Keep the returned bytes when measuring and embedding a face in the same document. Installed fonts can vary across machines. For reproducible output, supply a specific file as a [bundled resource](../application/host.md) and check the font license before distribution.

[Installed font fixture](../../../../library/tests/fixtures/media/installed.hap) <!-- checkout -->

## Inspect and subset private fonts

Pass a single TrueType or OpenType byte vector of at most 32 MiB to `std.graphics.font.Inspect`. A successful `face` contains `tables` with tags, byte offsets, lengths and declared checksums. `face.names` includes family, style, full name, PostScript name and version when Unicode name records are available. The pure inspector checks directory ranges, required horizontal metrics and Unicode mapping data. It does not install a font, execute hint programs or certify the file for an untrusted renderer.

| Call under `std.graphics.font` | Result |
| --- | --- |
| `Metrics face` | `units` per em, `ascent`, `descent`, line `gap`, `bounds` in x-min, y-min, x-max, y-max order, italic `angle` and `glyphs` count |
| `face Glyphs text` | Glyph IDs in scalar order using Unicode cmap format 12 or 4. A zero ID marks a missing glyph. A vector of scalar numbers is also accepted. |
| `face Advances ids` | `advances` in font units or `invalid` with the first bad glyph position |
| `Coverage face` | Sorted scalar numbers mapped to nonzero glyphs |
| `Embedding face` | `flags` from OS/2 fsType, permission `level`, `bitmapOnly` and whether outline embedding and subsetting are `allowed` and `subset` respectively |
| `face Subset text` | TrueType `bytes` for the text, scalar numbers or `⟨glyphs: ids⟩`, or `missing`, `denied`, `invalid` or `unsupported` |
| `faces Fallback text` | The first matching face from an ordered vector of boxed inspected faces. Read `faces`, `glyphs`, `advances` and `units` per scalar. `missing` lists positions with face index `¯1`. |

The subset keeps glyph zero, selected mappings and required composite outlines. Glyph IDs can change. Inspect the result before using its IDs. Composite cycles, more than 64 dependency levels and more than 4,096 components in a single glyph are rejected. Subsets preserve horizontal metrics and hinting and omit stale glyph-indexed shaping tables. Subsetting requires `glyf` and `loca` outlines. Supply a static face for document text. Check the original font license in addition to the embedding bits.

For a run measured in thousandths of an em, use `⌊ ((⌊ units ÷ 2) + 1000 × advances) ÷ units` to round once. The [publication guide](../formats/publishing.md#lay-out-text-and-pages) shows how to wrap and paginate these values.

[Font tests](../../../../library/tests/cases/graphics/fonts.hap) · [Subset and shaping fixture](../../../../library/tests/fixtures/media/fontsubset.hap) <!-- checkout -->
