# Pixels and image processing

[Library](../../README.md) · [Guides](../README.md) · [std.image](../../modules.md#image) · [Media packages](../../packages.md#media)

Use `std.image` to work with named image axes in memory. Start by converting a decoded image into an array, then choose an operation by its input shape.

[Media formats](formats.md) · [Drawing](audiovisual.md)

[Processing cases](../../../../library/tests/cases/media/pixels.hap) · [Format cases](../../../../library/tests/cases/media/rasterfiles.hap) <!-- checkout -->

[Named dimensions](#from-a-file-to-named-dimensions) · [Image operations](#image-operations) · [File profiles](#file-profiles)

## From a file to named dimensions

Image codecs exchange a record with positive integer `width` and `height` and a flat `rgba` byte vector in row order. Alpha is straight. Coordinates start at the upper left and increase rightward and downward. The standard budget is 16,777,216 pixels. Pass a smaller pixel count to `DecodeWithin` when reading untrusted inputs. A pixel budget does not bound encoded input size or all intermediate memory.

```hapanta
"Read two pixels and turn the row into a column" ⊨
    wire ← b"P3 2 1 255 255 0 0 0 0 255"
    ⟨image: row⟩ ↞ 2 std.media.ppm.DecodeWithin wire
    ⟨pixels: a⟩ ↞ std.image.Pixels row
    (@ a) ≡ "height"‿"width"‿"channel"
    (⍴ a) ≡ 1‿2‿4
    row ≡ (std.image.FromPixels a).image
    (std.image.Metadata row).info.opaque
    ⟨image: column⟩ ↞ row std.image.transform.Rotate 90
    column.height = 2
    ⟨limit: ⟨⟩⟩ ≡ 1 std.media.ppm.DecodeWithin wire
```

`FromPixels` accepts positional or canonically named H × W × 4 arrays of u8. Metadata describes the buffer and opacity. Original EXIF, profiles and file tags are separate. A transformation returns `⟨image: …⟩`. Invalid geometry returns `⟨invalid: ⟨⟩⟩`.

## Image operations

| Module under `std.image` | Inputs and behavior |
| --- | --- |
| `transform` | Crop with x, y, width and height. Flip along `"width"` or `"height"`. Rotate clockwise in multiples of 90 degrees. Resize by pixel centers with edge clamping. Affine takes the same output dimensions and method plus a row-major two-by-three inverse matrix. Out-of-bounds centers become transparent. Use exact coordinates and coefficients. |
| `filter` | `Convolve` takes a weight matrix with odd dimensions up to 31 × 31, a nonzero divisor and a bias. Blur uses a square of radius 0–15. Sharpen adds the four-neighbor Laplacian. Edges computes a Sobel magnitude. All clamp edges and preserve alpha. |
| `compose` | Apply an H × W byte Mask to alpha. Use foreground Over background at equal sizes. Composite clips an offset foreground onto the left-hand background. |
| `color` | ToHsv and ToHsl return degrees and two fractions. Their inverses return `rgb`. ToXyz, FromXyz, ToLab and FromLab use D65, Y normalized to 1 and f64 triples. Convert accepts from and to values of `"srgb"` and `"display-p3"`, clips to gamut and returns RGB bytes. No ICC file reader or rendering intents. |
| `histogram` | Count produces 256 bins from byte samples. Equalize uses the cumulative histogram. Contrast stretches a low/high interval and returns `samples`. |
| `morphology` | Erode, Dilate, Open and Close take a radius from 0 to 255 and return a byte `plane` using clamped square neighborhoods. |
| `features` | Components takes 4 or 8 and a flag matrix, returning `regions.count` and `regions.labels` with background 0. Corners takes a nonnegative Harris threshold and a byte plane, returning x, y and response vectors under `corners`. |

```hapanta
"Resize a gradient and mask its alpha" ⊨
    red ← 255u8‿0u8‿0u8‿255u8
    blue ← 0u8‿0u8‿255u8‿255u8
    base ← (std.graphics.canvas.Create ⟨width: 2, height: 1, color: red⟩).image
    row ← (base std.graphics.canvas.Gradient ⟨from: 0‿0, to: 1‿0, first: red, last: blue⟩).image
    spec ← ⟨width: 1, height: 1, method: "linear"⟩
    pixel ← (row std.image.transform.Resize spec).image
    half ← (pixel std.image.compose.Mask 1‿1 ⍴ [128u8]).image
    half.rgba ≡ 128u8‿0u8‿128u8‿128u8
```

Use `"nearest"` for labels and `"linear"` for bilinear interpolation weighted by alpha. Operations use the stored color values. Drawing remains in `std.graphics.canvas` for Line, Rectangle, Circle and Gradient, and `std.graphics.vector` for polygon Fill and path Stroke. Circle takes x, y, radius and color. Gradient interpolates all four channels and extends the endpoint colors.

```hapanta
"Remove an isolated light sample" ⊨
    a ← "height"‿"width" @ 3‿3 ⍴ (std.bytes.Unhex "00000000ff00000000").bytes
    1 = (std.image.histogram.Count a)[255]
    1 = (4 std.image.features.Components a > 0u8).regions.count
    clean ← (1 std.image.morphology.Open a).plane
    0 = (4 std.image.features.Components clean > 0u8).regions.count
```

## File profiles

Single images use `std.media` with the format name below. Encode returns bytes. Decode and DecodeWithin return an image unless a specialized payload is listed. Keep [PNG, JPEG, BMP, GIF, TIFF, QOI, WebP and AVIF](formats.md) at their existing paths.

| Module | Supported exchange |
| --- | --- |
| `ppm`, `pgm`, `pbm` | Single plain or raw maps, comments between tokens, maxval through 65535 scaled to bytes and MSB-first bitmap rows. Writes opaque raw maps with eight-bit samples or thresholded one-bit luma. |
| `ico`, `cur` | One PNG directory entry, 1–256 pixels per dimension. Cursor input and returned `cursor` contain image and hotspot with zero-based x and y. No DIB entries. |
| `dds`, `ktx`, `ktx2` | Single 2D RGBA8 level. Legacy DDS with pitch and little-endian RGBA masks, little-endian KTX with GL_RGBA8, or KTX2 VK_FORMAT_R8G8B8A8_UNORM with a linear BT.709 descriptor. Readers require those specific layouts. No compressed blocks, mip chains or arrays. |
| `exr` | Uncompressed scanline OpenEXR v2. Encode takes H × W × 4 f32 RGBA. Decode returns named `pixels`. The reader requires matching zero-origin windows, A/B/G/R planes and ascending offsets. |
| `hdr` | Radiance -Y +X RGBE. Input and returned `pixels` are H × W × 4 u8, with a shared exponent in the last channel. Supports flat and modern per-channel RLE, excluding legacy repeat markers. |
| `fits` | BITPIX 8 primary HDU with two axes or three RGB planes. Writes opaque RGB in planar order. No scaling, blank mapping or extensions. |
| `svg` | Parse returns a static scene. Write accepts that scene. RenderWithin takes a pixel budget and scene. Explicit integer viewport, nonnegative integer rectangles and circles, solid #RRGGBB fills or black, transparent background and pixel-center sampling. No paths, CSS, scripts or external loads. |
| `heif` | Parse and Pack exchange a single HEIC hvc1 item with width, height, hvcC config and length-prefixed HEVC sample. Framing checks cover parameter arrays and random-access NAL headers. Decode uses the existing installed OS HEIF decoder after size checks. No HEVC encoder, grids or auxiliary planes. |
| `jxl` | Parse extracts encoded width, height and codestream from raw JPEG XL or a standard boxed stream with jxlc or ordered jxlp. Pack wraps a supplied codestream. Only size fields and framing are inspected. No entropy validation or pixel codec. |
