# Thumbnail contact sheet

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](image.hap) · [C](image.c) · [C++](image.cpp) · [Rust](image.rs) · [Go](image.go) · [Java](Image.java)

Turn a batch of sixteen binary grayscale images into one high-contrast contact sheet. This exercises the PGM reader, typed image frames, downsampling, a per-image brightness map, sheet layout and the PGM encoder. The clock includes parsing and final file creation.

| Profile | Small | Standard | Image content |
| --- | ---: | ---: | --- |
| `photo` | 16 × 64×64 pixels | 16 × 256×256 pixels | A two-axis light gradient with bounded noise |
| `scans` | 16 × 64×64 pixels | 16 × 256×256 pixels | Bright paper and repeating dark lines with offsets that vary by frame |

Each frame has a binary PGM header `P5\nW H\n255\n` immediately followed by `W × H` unsigned samples in row-major order. The dimensions are ASCII decimal numbers. All sixteen frames have the same dimensions. The reader processes this particular valid PGM subset without searching for delimiters in the raster, where a pixel can itself have value 10.

## Pipeline

1. Read the dimensions and locate the first pixel. A frame carries its width, height and pixel data.
2. Sum each nonoverlapping 2×2 block into a wide integer. The thumbnail has `floor(W/2)` columns and `floor(H/2)` rows. Drop any unpaired bottom row or right column.
3. Compute the sum `T` of the block values in this frame and let `k` be the number of blocks. A block with value `v` becomes white (255) when `v × k ≥ T`. All others become black (0). This gives an exact comparison with the local mean.
4. Place thumbnail `i` at tile row `floor(i/4)` and column `i mod 4`. The sheet has four rows of four thumbnails with no gaps.
5. Encode the sheet as a single P5 file. For the standard input the output is **262,159 bytes** with a 512×512 raster.

The reference distributes individual input pixels into bins and computes destination coordinates for every output pixel. It checks the complete PGM header and raster.

## Worked example

The example uses 5×5 images with an unpaired bright border. The first frame has the following intensities.

```text
  0   0   1   1 255
  0   0   1   1 255
  1   1   2   2 255
  1   1   2   2 255
255 255 255 255 255
```

The four block sums are `[0, 4, 4, 8]`. Their mean is 4. The preview is `[0, 255, 255, 255]` in row-major order. The dark quadrant moves between frames. The 8×8 sheet has 16 black pixels and 48 white pixels. The worked test checks the position of each one.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/image/image.hap
hapanta test tools/benchmarker/suites/macro/image/image.hap
```

`SampleGallery` decodes the final contact sheet as an 8 by 8 matrix. Count 16 black pixels and 48 white pixels. Inspect the incomplete edge blocks in the original images to see which pixels the downsampler discards.
