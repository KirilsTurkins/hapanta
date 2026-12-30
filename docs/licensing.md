# Hapanta licensing

[Documentation](README.md) · [Component audit and verification](implementation/license-audit.md) · [Distribution notice](../LICENSES/NOTICE.txt)

Copyright 2026 Kirils Turkins. These scopes apply to original Hapanta material. Existing third-party notices and explicit file licenses take precedence.

| Material | License |
| --- | --- |
| Compiler, runtime, library, starter code, benchmark suites, tools, build scripts, tests and remaining project code | [Apache-2.0](../LICENSE) |
| Original documentation prose, including README files, design notes, specification and the [array illustration](../assets/hapanta-arrays.svg) | [CC-BY-4.0](../LICENSES/CC-BY-4.0.txt) |
| Illustrative code snippets in documentation and original example fixtures under `compiler/tests/regression/` (`workspace/`, `telemetry/`, `numerics.hap`, `vocabulary.hap`) and `compiler/tests/machine/embedding/` | [MIT-0](../LICENSES/MIT-0.txt) |
| Original benchmark reports in Markdown and PDF, and their SVG charts including the overview | [CC-BY-4.0](../LICENSES/CC-BY-4.0.txt) |
| Original raw benchmark [results](../tools/benchmarker/results/) (`run.json`, `samples.csv`, `http-dataset.json`) and synthetic [fixtures](../tools/benchmarker/fixtures/) (`desk.json.gz`, `tokens.json`, `answers.json`) | [CC0-1.0](../LICENSES/CC0-1.0.txt) |
| Unicode tables, encoding indexes, Internet registries, compression and media data, vendor headers and Go binaries | [Component-specific notices](implementation/license-audit.md#incorporated-material) |

For attribution, credit Kirils Turkins, identify the Hapanta document or chart and version or run, link to the source when available and to [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), and indicate changes. The specification's glyph readings follow the prose terms and its illustrative examples follow MIT-0.

Kirils Turkins dedicates the original Hapanta raw benchmark datasets under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). The [portable report](../tools/benchmarker/results/report.zip) includes the [benchmark notice](../tools/benchmarker/results/BENCHMARK-NOTICE.txt). Each member keeps its own terms. Running the benchmarker does not dedicate another user's measurements.

The [project icon](../assets/hapanta-icon.svg) and its [package](../assets/hapanta-package-icon.svg) and [workspace](../assets/hapanta-workspace-icon.svg) variants are excluded from these grants. No trademark license is offered. Obtain separate permission for those marks or omit them when redistributing a modified project. The CLI, desktop and backend starters each include the project icon at `resources/app-icon.svg`. The same exclusion applies to these copies.

## What to redistribute

The toolchain does not assign a license to your own source. Choose one for the work you add. Keep the terms that apply to material you received.

| What you share | What to include |
| --- | --- |
| Hapanta sources or a fork | Keep [LICENSE](../LICENSE), the [notices](../LICENSES/), relevant adjacent data licenses, copyright and attribution notices. Mark modified files prominently. Retain the [documentation license](LICENSE) when sharing documentation. |
| An installed toolchain | Keep `standard/LICENSE`, `standard/NOTICE.txt`, `standard/LICENSES/` and the package-local licenses. [Installer verification](../tools/installer/tests/notices.hap) compares the installed notices with the source files. |
| A project from `hapanta new` | Keep `HAPANTA-NOTICES.txt` for the supplied code and README. It is separate from your own project license. If the notice is missing, copy `standard/NOTICE.txt` from the matching toolchain. Replace `resources/app-icon.svg` with your own artwork before rebuilding for distribution unless you have separate permission to use the mark. |
| A [source library](guides/packages.md) (`.hlib`) | Keep source headers and attach the applicable licenses and notices alongside the archive. Review included private helpers too. The archive omits adjacent license files. |
| A native application, static library or standalone Go tool | Ship a copy of the matching `standard/NOTICE.txt` in the distribution or its accompanying materials. The file collects the applicable texts across features and platforms. Add notices for your own dependencies, resources and modifications. |
| A [Windows launcher](implementation/distribution.md) | The launcher embeds the component notices and writes them with the publisher's notices to `NOTICE.txt`. Pass `--notice FILE` to `hapanta pack` for each additional publisher notice. For a raw HIR distribution, supply the matching component notices separately. |

These are practical packaging instructions. The linked license texts govern. Review separately supplied packages, fonts, platform libraries and tools before including them in a distribution.
