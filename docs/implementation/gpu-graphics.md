# Drawing with GPU-compiled Hapanta equations

[Implementation](README.md) · [Native GPU execution](gpu.md) · [Compiler coordination](gpu-compiler.md) · [Graphics guide](../library/guides/media/audiovisual.md)

The [shader module](../../library/packages/graphics/drawing/shader.hap) contains ordinary Hapanta equations. A call to a marked equation is eligible for native execution on the GPU. The result remains a Hapanta array that other graphics packages, encoders or a window can consume. There is no separate shader-language calling convention for users.

## One library surface

```hapanta
"Both graphics entry points accept ordinary arrays" ⊨
    rgba ← 1u8‿2u8‿3u8‿127u8‿5u8‿7u8‿11u8‿0u8
    pixels ← 1‿2‿4 ⍴ rgba
    result ← ▦(std.graphics.shader.Invert std.graphics.shader.SwapRB pixels)
    image ← ⟨width: 2, height: 1, rgba: rgba⟩
    shader ← (std.graphics.shader.Compile "bgra invert").shader
    shaded ← shader std.graphics.shader.Apply ⟨image: image⟩
    (, result) ≡ shaded.image.rgba
    252u8‿253u8‿254u8‿127u8‿244u8‿248u8‿250u8‿0u8 ≡ , result
```

An RGBA cell has four bytes. In a `height‿width‿4` array the first two axes identify the pixel and the final axis is the cell. The same verb accepts one pixel or a frame of pixels, including an empty frame. `Invert` complements RGB and preserves alpha. `SwapRB` exchanges red and blue and preserves green and alpha. Neither operation premultiplies the channels.

## From a library call to an image

A [caller kernel](../library/guides/media/audiovisual.md#pixel-programs)
receives a three-axis RGBA frame after the same image and size checks.
The library calls the supplied verb directly. The compiler decides how
to run it. The library then checks the result kind and axes before
returning the flattened pixels. For a compiled word program the steps
are as follows.

1. [Validate the program and job](../../library/packages/graphics/drawing/program.hap) before attempting specialization. Check channel indices, stack height, uniform availability, work limits, image dimensions and payload shape, including for a caller-constructed program.
2. Select an ordinary marked Hapanta equation for a recognized program. A whole image can enter one invocation as a frame of pixels. The two-step `bgra invert` case selects `SwapNegative`. That marked equation calls the public `SwapRB` and `Invert` verbs in sequence.
3. [Compile the equation](gpu-compiler.md) for the CPU and, when suitable, a local GPU. On Turing the fused expression uses a byte permutation and a word-sized exclusive or. On Xe-LP the same selector becomes shifts and masks on SIMD8 registers. Each lane needs one source pixel and one output pixel. The intermediate permutation stays in a register.
4. Return the checked color or rebuild the image with the original metadata. [The tiled evaluator](../../library/packages/graphics/drawing/fragments.hap) continues to evaluate general programs, including texture reads, uniform-dependent expressions and stack operations. Its source pixels remain unchanged across tiles.

The marked expression and the shader program can reach the same [fused map](gpu-compiler.md#fusing-marked-calls). Without an enclosing mark the two individual library calls can make separate placement decisions. Materializing an intermediate image still introduces a boundary.

### Packed masks and arithmetic

After validation, `Apply` follows a sequence of swizzles, inversions and
bit operations with constant or uniform masks. For each output channel
it tracks the selected source channel and the results for an all-zero
and all-one byte. Each bit can be copied, inverted or set to a constant.
With responses `low` and `high` the result is
`low ⊻∵ ((low ⊻∵ high) ∧∵ source)`. Moving alpha through the RGB positions
before an inversion therefore changes which source channels are inverted.

For the identity and red-blue selectors, skip identity masks and fuse the
selector with the first remaining operation. Each packed RGBA map accepts
two inputs, so independent keep and flip masks require up to two maps.
For example, `bgra u0 xor` uses one map with a broadcast four-byte uniform.
Two consecutive inversions cancel without a device submission.

Other programs work on tiles of at most 1,024 pixels. The compiler can
place the arithmetic for saturation, products, absolute differences,
averages, luminance and interpolation on the device. Rounding divisions
stay exact in Hapanta. For `dup luma u0 mix` the luminance numerator has
one result per pixel, and interpolation has one result per channel.
[Pixel tests](../../compiler/tests/app/graphics_compute_test.go) compare
the bytes with independent calculations and check the submission sizes
when a supported device is present.

### Color and texture rules

Keep the original [software renderer](../../library/packages/graphics/drawing/render.hap) and image semantics as the reference. For example, a neighboring read comes from the original texture and clamps to the edge. A later tile cannot read a previous tile's new color. A transparent pixel can still contain nonzero RGB samples. Keeping those bytes intact is observable through file encoding and equality tests.

## Rasterization and scalable frames

The [draw routine](../../library/packages/graphics/drawing/render.hap) clips the inclusive sample box to the viewport. A triangle covers at most one interval on each row. Compute its endpoints first. A thin diagonal triangle can cross a million-pixel rectangle without constructing a million x coordinates, y coordinates or edge weights.

For each directed edge from `p` to `q`, multiply its coordinate differences `dx` and `dy` by the sign of the triangle area. The inside test on a row is then `dy × x ≤ end`.

```hapanta
origin ← p[0]
offset ← rows - p[1]
end ← ▦((dy × origin) + dx × offset)
```

A positive `dy` contributes the upper endpoint `⌊ end ÷ dy`. A negative one contributes the lower endpoint `⌈ end ÷ dy`. A horizontal edge is already accounted for by the top and bottom rows. The marked maximum of the lower bounds and minimum of the upper bounds retain both boundary samples. An empty interval contributes zero pixels. A prefix sum of the lengths maps each covered position to its row-major index without a rectangle-sized grid.

The depth numerator is affine in the sample coordinates. Calculate its first value per row with a four-input map and advance by a constant difference for the remaining samples. Divide exactly by the signed area. Flat faces need just one depth value repeated across their spans. Compare only covered samples and keep the first fragment on a tie. A coordinate or slope outside the device proof goes through the arbitrary-precision CPU rule.

Solid paint updates complete four-byte cells in one selection. Existing clip, brush and alpha compositing behavior still applies. [Go tests](../../compiler/tests/app/device_raster_test.go) independently evaluate all three edges at every pixel and use exact rational numbers to compare every resulting color and depth after each draw.

### Conditions for parallel depth selection

[The current draw algorithm](../../library/packages/graphics/drawing/render.hap) accepts both windings, includes shared edges, skips zero area and replaces a pixel only for strictly smaller rational depth. Parallelizing across triangles is a possible further optimization. It requires the following stronger proof.

Normalize the signed doubled area and edge weights together so `A > 0`. A sample is covered exactly when `u,v,w` are all nonnegative. They sum to `A`. For vertex depths `za,zb,zc` form `N = u×za + v×zb + w×zc`. The candidate represents `N/A` and carries its original draw and triangle ordinal.

```text
compare (N, A, ordinal) with (P, D, earlier)
    choose N/A if N × D < P × A
    choose P/D if N × D > P × A
    on equality the earlier ordinal wins
    the incoming target precedes every new primitive
```

This is a minimum under a total order. Merge candidates within a group, between groups or across chunks in any order. Keep the winning source identity for its color. A masked-out or degenerate primitive supplies no candidate. Compare only covered samples. Reconstruct the ordinary exact rational when the depth value becomes observable.

| Proven input range | Safe arithmetic |
| --- | --- |
| Absolute sample and vertex coordinates at most 2,048, absolute vertex depths at most 1,024 | A determinant is bounded by `8 × 2048² = 2²⁵`. A covered numerator is bounded by `2³⁵`. Products comparing two such candidates are bounded by `2⁶⁰`. Signed 64-bit arithmetic suffices, including comparison against the standard initial depth `1000000001/1`. |
| Current integer mesh limits | Coordinates and depths have magnitude at most `10⁹`. Raster coordinates are also inside that bound. Determinants fit signed 64 bits since `8 × 10¹⁸ < 2⁶³`. Covered numerators have magnitude at most `8 × 10²⁷ < 2⁹³`. Products between candidates have magnitude at most `6.4 × 10⁴⁶ < 2¹⁵⁶`. Signed 96-bit and 160-bit temporaries suffice. Implement them using proven limb operations. |

Widen **before** multiplication. Test signs directly instead of multiplying the area by an edge. A positive denominator permits the cross comparison. Incoming targets constructed outside the renderer may contain arbitrary exact depths. Validate their representation independently. A useful split is a marked reduction over the new geometry followed by one ordinary exact comparison per covered pixel against the external depth. Use it only when the original validation and fault order survive. Keep the host comparison outside the marked calculation. A target whose depth bounds are proven can stay on the GPU throughout.

## Presenting the result

An application can use the existing window or image facilities after producing an ordinary frame. Device compilation does not bypass the desktop compositor. There is no driver-specific display handle in a Hapanta image, no ownership transfer to a GPU resource and no zero-copy presentation guarantee. Frame readback counts when measuring throughput.

## A complete frame

The [scene example](../../compiler/tests/app/testdata/scene.hap) draws an alpine lake. It builds one color ramp per row, expands the rows into a background, clips indexed triangles to the target, tests depth, converts the entire BGRA surface to RGBA and writes a PNG. Its only effect is publishing the result to the granted directory. Run it from the repository root with a fresh output directory.

```powershell
$images = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString()))
hapanta run compiler/tests/app/testdata/scene.hap --grant "files=replace:$($images.FullName)" --gpu-trace
Get-Item (Join-Path $images.FullName "scene.png")
```

The last `SwapRB` sees 92,160 pixels. A discrete GPU would need 368,640 input bytes and the same number back for one operation per pixel. A CPU choice here is reasonable even when device execution is available. Replace `--gpu-trace` with `--gpu-probe` to qualify the hardware path. The [Go test](../../compiler/tests/app/device_scene_test.go) checks independent pixel values with a PNG decoder and compares the complete encoded frame across available paths.

## Evidence and acceptance

Use `hapanta test library/tests/cases/graphics/shader.hap --gpu-trace` for normal placement. Run `hapanta test library/tests/cases/graphics/shader.hap --gpu-probe` to exercise a supported adapter even for tiny frames. The [tests](../../library/tests/cases/graphics/shader.hap) compare direct cells, framed images, compiled programs, alpha values, invalid programs, texture boundaries and uniforms. The [raster test](../../compiler/tests/app/device_raster_test.go) compares every channel and every depth against an independent Go reference after each primitive. It exercises clipping, both windings, occlusion, equal depths, degenerate geometry and large exact coordinates. The [release test](../../compiler/tests/app/device_test.go) checks the marked library call after the source has been removed. The CPU expectation and a device trace answer different questions. Require both on a supported board.
