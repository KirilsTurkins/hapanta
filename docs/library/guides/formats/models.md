# Exchange ONNX graphs, SafeTensors and GGUF weights

[Library](../../README.md) · [Guides](../README.md) · [std.formats](../../modules.md#formats) · [Formats packages](../../packages.md#formats)

The interfaces accept in-memory byte vectors. `Encode` returns `⟨bytes⟩` and `Decode` returns `⟨model⟩` on success. Supply file access and byte budgets at the application boundary. Decoding never fetches an external file, executes a graph or grants a model access to the host.

| What needs to travel | Choose | Stored content |
| --- | --- | --- |
| A named graph with typed inputs, operators and outputs | [ONNX](https://onnx.ai/onnx/repo-docs/IR.html) | Inline inference graph, operator sets, attributes and initializers |
| Named tensors with string metadata | [SafeTensors](https://github.com/safetensors/safetensors#format) | Checked JSON directory and contiguous tensor data |
| Typed model metadata and aligned weights | [GGUF](https://github.com/ggml-org/ggml/blob/master/docs/gguf.md) | Little-endian version 3 directory, typed arrays and dense or packed weights |

## Keep weights typed

The codecs use named records with `name` and `values`. Put a box around each record when assembling tensors of different ranks or types. `Decode` returns boxed tensors, so open an entry with `⊃`. Fixed-width numeric values keep their width and shape. Convert default integers explicitly before writing. A scalar has shape `⍳ 0` and one cell. A zero extent represents no cells.

```hapanta
"Save two parameters and reuse a restored weight matrix" ⊨
    w ← ⊂ ⟨name: "W", values: 2‿1 ⍴ 3f32‿4f32⟩
    b ← ⊂ ⟨name: "bias", values: [1f32]⟩
    meta ← [⟨key: "source", value: "linear"⟩]
    ⟨bytes: data⟩ ↞ std.formats.safetensors.Encode ⟨metadata: meta, tensors: w‿b⟩
    ⟨model: f⟩ ↞ std.formats.safetensors.Decode data
    f.metadata ≡ meta
    weights ← (⊃ f.tensors[0]).values
    (1f32‿2f32 +.× weights) ≡ [11f32]
    ¬ ("model" ⍙ std.formats.safetensors.Decode ¯1 ↓ data).exists
```

SafeTensors metadata is a vector of string `key` and `value` pairs. The name `__metadata__` is reserved. The eight-byte prefix counts UTF-8 header bytes. The writer aligns that header with spaces. A reader sorts entries by their relative data offsets, with empty intervals first at the same offset. Look up tensors by name when order matters. Duplicate names, overlaps, gaps, unreferenced bytes and inconsistent byte counts are errors.

Use up to 100,000 tensors and 100,000 metadata entries. The header limit is 100,000,000 bytes with JSON depth 6, 8,000,000 items and 20 digits per number. Dense tensors support up to 64 dimensions with extents through 2,147,483,647. Their nonzero extent product must fit a signed 64-bit index.

## Describe an inference graph

The following graph maps batches of two features to a single score using matrix multiplication. `¯1` means an unknown extent and the corresponding `symbols` entry can bind a name. Omit `symbols` for entirely concrete or anonymous shapes. Use an empty symbol on every concrete axis.

```hapanta
"Exchange a graph with one dense initializer" ⊨
    x ← ⟨name: "X", dtype: "F32", shape: ¯1‿2, symbols: "batch"‿""⟩
    y ← ⟨name: "Y", dtype: "F32", shape: ¯1‿1, symbols: "batch"‿""⟩
    w ← ⟨name: "W", values: 2‿1 ⍴ 3f32‿4f32⟩
    node ← ⟨op: "MatMul", inputs: "X"‿"W", outputs: ["Y"]⟩
    graph ← ⟨name: "dot", inputs: [⊂ x], outputs: [⊂ y],
        nodes: [⊂ node], initializers: [⊂ w]⟩
    m ← ⟨ir: 9, opsets: [⟨domain: "", version: 18⟩], graph: graph⟩
    ⟨bytes: data⟩ ↞ std.formats.onnx.Encode m
    ⟨model: decoded⟩ ↞ std.formats.onnx.Decode data
    (⊃ decoded.graph.inputs[0]).symbols ≡ "batch"‿""
    (⊃ decoded.graph.initializers[0]).values ≡ w.values
    (⊃ decoded.graph.nodes[0]).op ≡ "MatMul"
```

- A model supplies `ir`, `opsets` and `graph`. Optional fields include `producer`, `producerVersion`, `version`, `domain`, `doc` and string-pair `metadata`. This profile accepts IR version numbers 4 through 14 for the fields described here. Check target-runtime support separately.
- A graph supplies `name`, `inputs`, `outputs` and topologically ordered `nodes`. Optional `values` describes intermediate ports. `initializers` contains named inline tensors. An initializer matching an input supplies a default of compatible type and shape.
- A node supplies `op`, `inputs` and `outputs`. Its optional `domain` must occur in `opsets`. Empty input names mark omitted optional arguments. Every nonempty node output introduces a fresh value. `unbound` identifies an unresolved reference and `definition` a bad output declaration.
- Optional node `attributes` contain boxed `name`, `kind` and `value` records. Kinds are `"float"` for `f32`, `"int"` for signed 64-bit values supplied as exact integers, `"string"` for text and `"tensor"` for a named tensor record. Their list forms are `"floats"`, `"ints"`, `"strings"` and `"tensors"`. The kind remains explicit for empty lists.
- The [ONNX protobuf schema](https://github.com/onnx/onnx/blob/main/onnx/onnx.proto) permits several physical representations. The reader accepts raw numeric bytes, packed or unpacked numeric repetitions and UTF-8 string tensors. The writer normalizes numeric tensors to `raw_data`. A message can have up to 1,048,576 fields after expanding packed values.

This is structural interchange. Operator-specific type inference, execution, training graphs, sparse initializers, external weights, local functions, control-flow subgraphs and non-tensor value types are outside this profile. Unknown wire fields fail decoding. An accepted operator name does not imply runtime support for that operator.

## Store typed metadata and packed weights

GGUF records metadata as boxed `key` and `value` pairs. The value carries its actual scalar type. Use a vector for an array or a vector of boxes for nested arrays. `general.architecture` is required. `general.alignment` is an optional `u32` multiple of eight, from 8 through 1,048,576. The default is 32. The codec reverses dimensions on the wire because GGUF lists the fastest dimension first. The payload itself remains in the same order.

```hapanta
"Preserve alignment, a vocabulary and a quantized block" ⊨
    arch ← ⊂ ⟨key: "general.architecture", value: "llama"⟩
    version ← ⊂ ⟨key: "general.quantization_version", value: 2u32⟩
    words ← ⊂ ⟨key: "tokenizer.ggml.tokens", value: "a"‿"β"⟩
    alignment ← ⊂ ⟨key: "general.alignment", value: 64u32⟩
    raw ← ⟨dtype: "Q4_0", shape: 1‿32, bytes: [18] ▽ [0u8]⟩
    tensors ← [⊂ ⟨name: "output.weight", values: raw⟩]
    m ← ⟨metadata: arch‿version‿words‿alignment, tensors: tensors⟩
    ⟨bytes: data⟩ ↞ std.formats.gguf.Encode m
    0 = 64 ∣ ≢ data
    ⟨model: f⟩ ↞ std.formats.gguf.Decode data
    f ≡ m
```

This example demonstrates storage only. A complete model for an inference engine needs its architecture-specific metadata and tensors. GGUF tensor names occupy 1 to 64 UTF-8 bytes and shapes have one to four positive extents. Metadata keys use lowercase ASCII letters, digits, underscores and dot-separated segments. Arrays allow up to 1,000,000 elements and 16 levels of nesting. There may be up to 100,000 tensor entries and 100,000 metadata entries.

## Select a storage type

| Format | Hapanta values | Opaque `dtype` in `⟨dtype, shape, bytes⟩` |
| --- | --- | --- |
| SafeTensors | Signed and unsigned 8, 16, 32 and 64-bit integers, `f32`, `f64` and flags | `F16`, `BF16`, `F8_E4M3`, `F8_E5M2`, `C64` |
| ONNX | Same numeric types and flags, plus UTF-8 text | Same opaque types as SafeTensors plus `C128` |
| GGUF weights | Signed 8, 16, 32 and 64-bit integers, `f32` and `f64` | `F16`, `BF16` and the packed blocks below |

ONNX port labels for native types use `I8`, `U8`, `I16`, `U16`, `I32`, `U32`, `I64`, `U64`, `F32`, `F64`, `BOOL` and `STRING`. Supply opaque cell bytes in little-endian order. They are preserved without conversion. For quantized GGUF rows the last Hapanta dimension must be a whole number of blocks and `general.quantization_version` must be a `u32`.

| GGUF layouts in order | Cells per block | Bytes per block in the same order |
| --- | ---: | --- |
| `Q4_0`, `Q4_1`, `Q5_0`, `Q5_1`, `Q8_0` | 32 | 18, 20, 22, 24, 34 |
| `Q2_K`, `Q3_K`, `Q4_K`, `Q5_K`, `Q6_K` | 256 | 84, 110, 144, 176, 210 |

These [block encodings](https://huggingface.co/docs/hub/gguf) remain packed. This codec does not quantize or dequantize weights. Treat `unsupported`, `invalid`, `limit` and propagated scalar, JSON or Protobuf errors as failures. Check for the success tag before selecting any tensor, including after a truncated read.
