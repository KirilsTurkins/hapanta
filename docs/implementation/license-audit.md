# Hapanta component and license audit

[Implementation](README.md) · [License scope and redistribution](../licensing.md) · [Notice manifest](../../cmake/NoticeFiles.txt)

The review on 29 December 2026 covered the source checkout, embedded data, example fixtures, generated documentation, benchmark downloads, starters, native build inputs, launcher and installer. The [inventory check](../../compiler/tests/licenses/) enumerates tracked and non-ignored untracked files that exist in the working tree. It skips no file on account of its size. Build caches, temporary setup directories, local credentials, restored packages, Git history and downloads supplied by an operator are outside that source inventory.

## Distribution checks

- **Windows x64.** The test installer preserved all 13 files in the notice manifest and the combined `standard/NOTICE.txt`. The CLI, desktop and backend starters carried the same notice. The launcher's `prepare` command wrote the complete component notice followed by the publisher's credit. Linux and macOS received source and dependency review only.
- **Source libraries.** A sample `.hlib` retained comments in the included source. The adjacent license and notice files stayed outside the archive. [Publish them alongside the library](../guides/packages.md).
- **Benchmark downloads.** The [archive check](../../compiler/tests/licenses/components.go) compares every member of `report.zip` with its standalone file. A full export contains 73 SVGs, three raw datasets, two report editions and the [benchmark notice](../../tools/benchmarker/results/BENCHMARK-NOTICE.txt).

## Incorporated material

The project license applies to original implementation work. The following notices apply to material incorporated into it. A reference to a specification alone does not establish that its text or code was copied.

| Material and source | Where it is used | Terms and evidence |
| --- | --- | --- |
| [Microsoft MsQuic v2.5.9](https://github.com/microsoft/msquic/tree/v2.5.9/src/inc) | [Windows QUIC headers](../../runtime/third_party/msquic/) | Both headers match the upstream files byte for byte. Preserve the [MIT notice](../../LICENSES/MsQuic.txt). The optional DLL is loaded from the host. |
| [Unicode Character Database](https://www.unicode.org/Public/18.0.0/ucd/) and Unicode IDNA data | [Character, case, direction, width, segmentation, normalization and IDNA tables](../../library/packages/text/unicode/), including the [White_Space ranges](../../library/packages/text/unicode/text.hap) from PropList.txt | The tables declare version 18.0.0. Keep the adjacent [Unicode License v3](../../library/packages/text/unicode/UNICODE-LICENSE.txt) with derived data. See the [upstream terms](https://www.unicode.org/license.txt). |
| [WHATWG Encoding indexes](https://encoding.spec.whatwg.org/indexes.json) | [East Asian](../../library/packages/text/codecs/east.hap) and [single-byte](../../library/packages/text/codecs/pages.hap) mapping tables | The [upstream license](https://github.com/whatwg/encoding/blob/main/LICENSE) applies BSD-3-Clause to material incorporated into source code. The [local notice](../../library/packages/text/codecs/INDEX-LICENSE.txt) identifies the repacking. |
| [IANA time zone database](https://data.iana.org/time-zones/tzdb/LICENSE) | [2026f transitions and aliases](../../library/packages/time/civil/tzdb.hap) | Public-domain data. The separate BSD exceptions for named upstream programs and manual pages do not appear in the generated table. |
| IANA [language subtags](https://www.iana.org/assignments/language-subtag-registry/language-subtag-registry), [media types](https://www.iana.org/assignments/media-types/) and [IPFIX elements](https://www.iana.org/assignments/ipfix/) | [Language](../../library/packages/text/language/registry.hap), [MIME](../../library/packages/messaging/mail/mime/registry.hap) and [flow](../../library/packages/network/telemetry/flow/registry.hap) registries | The [IANA and IETF dedication](https://www.iana.org/help/licensing-terms) applies [CC0](../../LICENSES/CC0-1.0.txt) to their rights in registry data. External specifications linked by a registry retain their own terms. |
| [Brotli dictionary](https://github.com/google/brotli/blob/v1.1.0/c/common/dictionary.bin) and [RFC 7932](https://www.rfc-editor.org/rfc/rfc7932) appendices A and B | [Dictionary and transforms](../../runtime/compression/dictionary.inc) | All 122,784 dictionary bytes match the v1.1.0 binary. Preserve the [Brotli authors' MIT license](../../LICENSES/Brotli.txt) and [IETF notices](../../LICENSES/IETF.txt). This comparison covers the dictionary words only. |
| [RFC 6716 Appendix A](https://www.rfc-editor.org/rfc/rfc6716#appendix-A) | [Opus narrowband tables](../../runtime/media/opus.cpp) | The [Opus notice](../../LICENSES/Opus.txt) comes from `COPYING` in the archive embedded in the RFC. Its archive digest matches the one printed in the RFC. Keep the IETF notice as well. |
| [HPACK](https://www.rfc-editor.org/rfc/rfc7541), [QPACK](https://www.rfc-editor.org/rfc/rfc9204) and [Zstandard](https://www.rfc-editor.org/rfc/rfc8878) | [HTTP static tables and Huffman lengths](../../library/packages/web/http/compression/), [Huffman fixtures](../../compiler/tests/app/header_codes_test.go), [Zstandard distributions](../../runtime/compression/zstd.cpp) | [IETF code components](https://trustee.ietf.org/documents/trust-legal-provisions/code-components-list-3/) include tables of values. [IETF.txt](../../LICENSES/IETF.txt) carries the [Revised BSD terms](https://trustee.ietf.org/documents/trust-legal-provisions/tlp-5/) and publication years. |
| [RFC 3454](https://www.rfc-editor.org/rfc/rfc3454), [RFC 4518](https://www.rfc-editor.org/rfc/rfc4518) and [RFC 3805](https://www.rfc-editor.org/rfc/rfc3805) | [LDAP mappings](../../library/packages/directory/ldap/schema/tables.hap) and [Printer MIB fields](../../library/packages/network/printing/mib/registry.hap) | The earlier Internet Society copyright statements are retained separately in [IETF.txt](../../LICENSES/IETF.txt). |
| [Go runtime and standard library](https://go.dev/LICENSE) | Windows launcher included in application bundles and setup, plus separately compiled Go utilities | Preserve [Go.txt](../../LICENSES/Go.txt) and [Go-components.txt](../../LICENSES/Go-components.txt). The latter collects notices from the [AMD64 memory routine](https://go.dev/src/runtime/memmove_amd64.s), math functions and selected standard-library cryptography packages. The build toolchain determines which objects are linked. |

The [digest integration test](../../compiler/tests/app/infrastructure_test.go) uses an input pattern and expected output from the BLAKE3 project under its [CC0 option](https://github.com/BLAKE3-team/BLAKE3#licenses). The [library conformance test](../../library/tests/cases/security/crypto.hap) credits expected results from Go's x/crypto package. Its [BSD license](https://github.com/golang/crypto/blob/master/LICENSE) matches [Go.txt](../../LICENSES/Go.txt) byte for byte. The original Hapanta tests retain their project license.

The Go dependency review used production file lists for Windows x64, Linux x64 and both macOS architectures with `CGO_ENABLED=0`. It found only Go-distribution packages and local packages. The Go distribution also carries vendored packages under `golang.org/x`. The selected copies of their license files matched the Go license. Recheck the selected sources when updating Go, changing architectures or enabling another build mode.

## Assets and generated material

- The [benchmark fixtures](../../tools/benchmarker/fixtures/) contain synthetic desk inputs, token templates and expected answers under CC0 1.0. The inventory hashes the distributed `desk.json.gz` and checks its JSON after decompression. It accepts a single gzip member with at most 2 MiB of decoded data.
- [The Hapanta icon](../../assets/hapanta-icon.svg) and its package and workspace variants are reserved project marks. Each [starter](../../tools/starters/templates/) bundles the original icon as `resources/app-icon.svg`. The [installation test](../../compiler/tests/app/notices_test.go) checks the copies against the original and verifies the notice.
- The [generator](../../tools/benchmarker/publication/) uses the [same credits](../../tools/benchmarker/publication/credits.hap) in the [Markdown report](../../tools/benchmarker/publication/markdown.hap) and in [SVG and PDF metadata](../../tools/benchmarker/publication/canvas.hap). The [archive](../../tools/benchmarker/results/report.zip) includes the [terms for the original raw data and reports](../../tools/benchmarker/results/BENCHMARK-NOTICE.txt). The PDF uses built-in font names, without embedded font files.
- The [specification publisher](../publishing.md) can subset local fonts. Check the actual font license and [embedding permissions](https://learn.microsoft.com/en-us/typography/fonts/font-faq) for each published document. Technical embedding flags alone cannot establish permission. A separate copy of the font requires its own redistribution rights.
- The [glyph index](../specification/30-glyphs.md) supplies readings and examples to the analysis API. Its output credits the source, version and respective CC BY and MIT-0 terms.

## Build and host boundaries

| Boundary | Review before shipping |
| --- | --- |
| Windows | The [support builder](../../cmake/NativeSupport.cmake) uses the Microsoft linker, SDK and statically linked runtime. Check the builder's [Visual Studio license](https://visualstudio.microsoft.com/license-terms/vs2022-ga-community/) and [redistribution terms](https://learn.microsoft.com/en-us/visualstudio/releases/2022/redistribution), including the use of prelinked support sections. Debug runtimes, SDK files and optional third-party DLLs require separate review. |
| Linux and macOS | The [native targets](../../runtime/Targets.cmake) use system services. Linux resolves X11 and Xft at run time, while macOS links system frameworks. Review the [GCC runtime exception](https://www.gnu.org/licenses/gcc-exception-3.1.html) or the applicable Apple toolchain terms for the actual build. Reassess any platform library added to a package. |
| Benchmarks | The [H2 driver](../../tools/benchmarker/suites/giga/README.md#h2-setup) comes from a local path or cache. No JAR, Java runtime, Rust compiler or external database is in the report. If distributing H2, follow its [MPL 2.0 or EPL 1.0 terms](https://www.h2database.com/html/license.html). |
| CI and packages | Hosted workflow actions run on the builder. Package restores, publisher resources, certificates, fonts and other user inputs have their own provenance. Audit each additional payload against the actual distribution. |

## Repeat the audit

From the root of a Git checkout, run the following command with Go on the path. It uses only the Go standard library. The [native workflow](../../.github/workflows/native.yml) runs the same check and its tests in the [Go workspace](../../tools/launcher/go.work).

```sh
GOWORK="$PWD/tools/launcher/go.work" go run ./compiler/tests/licenses
```

Append `-csv > build/license-inventory.csv` with an existing build directory for the file list, SHA-256 digests, sizes, scopes and terms. Keep the CSV outside tracked sources.

The check rejects unknown file types, unexpected binaries, unreviewed vendor paths, new Go dependencies, changes to pinned copies or dictionary bytes, missing notices and mismatched archive members. It checks for attribution on the reports and charts, and compares common copyright and SPDX headers with the declared scope. Human review remains necessary for new code or data in an existing source file. Update the source attribution, the [scope rules](../../compiler/tests/licenses/scope.go) and [notice manifest](../../cmake/NoticeFiles.txt) together.

After a [test-enabled build](testing.md), run `standard.sources`, `standard.staging` and `standard.projects`. The Windows launcher lifecycle test checks the component and publisher notices after materialization. The [installer verification](../../tools/installer/tests/notices.hap) checks the installed `standard/NOTICE.txt` and the files in [the manifest](../../cmake/NoticeFiles.txt) against the checkout. Recheck the dependency lists with `go list -deps` for the relevant target and inspect native link inputs whenever changing the toolchain.

The inventory records declared terms and review evidence. It cannot certify authorship, patent clearance, permission to use trademarks, a builder's commercial entitlements or the rights to externally supplied material.
