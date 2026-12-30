# Choosing a home for library code

[Library](../README.md) · [Maintenance](README.md) · [Contract catalog](../catalog/README.md)

Start with the behavior a caller needs. An operation that parses an address literal needs bytes and text. Resolving a host name needs a resolver. Both appear in `std.net`, but a URI reader needs only [the literal parser](../../../library/packages/network/addresses/literal.hap). This distinction decides which package owns the work.

## Choose the public path

- First look for an existing module that owns the input, result and invariants. A new cookie operation belongs in `std.http.cookie` alongside the existing parser and store.
- Give a distinct responsibility one child under the family a caller would browse. Use a short lower-case name. For example, `std.formats.xml` and `std.formats.json` share a family while keeping separate types, limits and failure rules.
- Keep a general operation on the parent when the family itself has a coherent interface. For example, `std.http.Method` belongs to HTTP across versions. A version-specific request parser belongs to `std.http.v1`.
- Use the existing roots before adding a new one. Reserve a new root for a broadly used foundation or a distinct family with several related modules. The catalog accepts one or two path components after `std`. A package directory may be deeper.
- Keep a single public path for each module. Renaming a file or moving its package never requires renaming the public path. A change to that path requires updating applications, the contract identifiers and their uses together.

## Find the owner

Run from the checkout root with the [test-enabled build](../../implementation/testing.md) on your `PATH`. In PowerShell, use

```powershell
$hap = (Get-Command hapanta).Source
& $hap standard --modules hapanta/web/http
& $hap standard --modules std.http
& $hap source std.http.cookie.Parse --path
& $hap standard --packages std.http.cookie
& $hap run tools/publisher --grant argv --grant stdout --grant files=read:. --grant "spawn=$hap" -- -impact "$PWD" std.http.cookie
```

The first command follows the directory tree. The second follows the public names. Both list one row per public module. A family such as `hapanta/web/http` can include private packages such as [headers](../../../library/packages/web/http/headers/package.hap). The package view includes imports, including private owners. A group such as `std.http` names a public interface.

The impact report shows one shortest import path to each dependency and from each dependent. Replace `std.http.cookie` with `hapanta/web/http/headers` for a peer-only package or `all` for the whole workspace. Counts include the selected package and every source module in its transitive imports. They exclude manifests. Two import paths to one package count once. The dependent count excludes the selected package.

For a real application, use `hapanta standard --used` and `hapanta standard --bindings` with its entry. Those commands can tell you which operations the application selects. The package report cannot tell you the number of bytes in the executable, the time to compile it or the authority it will need.

## Choose a boundary

A directory without a manifest groups related work. Only a leaf owns a [package manifest](../../../library/packages/web/http/state/package.hap). Include the leaf path once in [workspace.hap](../../../library/packages/workspace.hap). The same path under `hapanta/` is the package identity. Keep a single concept in each module and split a package when another client should be able to depend on one part independently.

| If the code needs to be used by | Where to put it | How to call it |
| --- | --- | --- |
| One equation or one source file | A local definition with `←` | Use its local name |
| Several files in the same leaf | A sibling file with the shared definitions marked `⇐` | Use `here.module.Name` |
| Several packages in this library | An exposed module in the narrowest owner. Add its file stem to `exposes` and give each caller a direct `needs` entry | Use `alias.module.Name` |
| An application | An exposed module with a public declaration in the same package | Use the public spelling under `std` |

For example, the [cookie module](../../../library/packages/web/http/state/cookie.hap) uses `httpfields.semantics.Date` for an expiry date. The alias `httpfields` resolves to [web/http/headers](../../../library/packages/web/http/headers/package.hap). Protocols with pseudo-headers also use [web/http/control](../../../library/packages/web/http/control/package.hap) to validate authorities and paths. This keeps URI parsing out of the cookie dependency graph. A peer can call the exposed helper. An application can only name members in the public catalog.

Use the same alias for the same owner across this workspace. The package index shows existing aliases. A new alias should describe what it supplies and avoid collisions with parameters. This is a library convention. Applications can choose their own aliases.

## Reuse packages across families

A package's directory describes the problem it owns. Any production package may declare a dependency on another production package. Prefer an existing peer when its contract fits. For instance, a document codec can reuse a byte encoding from a security package without copying the algorithm. Keep that helper independent of file access, credentials and network connections.

| Owner | Guidance |
| --- | --- |
| `ml` | Keep fitted models, evaluation and training on ordinary arrays. Put differentiation with calculus and model files with the format owners so either is usable independently of a training stack. |
| `network`, `web`, `messaging`, `directory`, `media`, `security` | Keep wire syntax separate from clients. Reuse a common rule only when acceptance, error positions and bounds agree. |
| `concurrency`, `system`, `storage`, `data`, `application`, `ui` | Compose values and capabilities at the appropriate boundary. Keep a model or query usable without starting the corresponding host service. |
| `development` | Test fixtures, benchmarks and tooling can use production features. Production packages cannot import these helpers. |

The [graph check](../../../tools/publisher/catalog/packages.hap) checks the development boundary, declared targets, unique aliases, leaf ownership and acyclic imports. The [catalog audit](../../../library/tests/catalog/dependencies.hap) checks the source references behind each edge. If two packages need each other, identify the smaller shared rule and give it an owner below both clients.

Keep protocol policy close to the protocol. For example, [text fields](../../../library/packages/text/fields) provides token and bounded decimal operations. An HTTP field and an LDAP filter still decide which characters and lengths to accept. The [percent codec](../../../library/packages/text/escaping/percent.hap) encodes data. A URI or form reader decides when to split the input and how to interpret a plus sign.

## Add a public operation

1. Write the equation, including a short `⍝` description for readers of the actual source. Add success, boundary and failure examples to the relevant Go application tests or Hapanta regression suite. Exercise both optimized and reference execution for a changed algorithm.
2. Open one `HAP_MODULE` block per source file in the owner’s `public.def`. Keep the description immediately before the first member. Use a bare `///` for a paragraph break. Links in the description are relative to [modules.md](../modules.md).
3. Edit the appropriate [contract page](../catalog/README.md). Use the public module path without `std.` and append one slice label, as in `http.cookie.codec`. The author supplies the slice identifier, the direct contracts it uses and the member list. Use `-` for no dependencies. A new row can use `-` for the package, stage and access cells. The index tool fills those three cells. Keep all members of one slice at the same stage and access role.
4. Rebuild, regenerate the indexes and check the result. Check the immediate caller and any affected [starter templates](../../../tools/starters/templates) or [benchmarker suites](../../../tools/benchmarker/suites).

For example, these lines illustrate the start of the cookie declarations in the [state package](../../../library/packages/web/http/state/public.def).

```c
HAP_MODULE(std.http.cookie, cookie)
/// Read cookies from an HTTP request and prepare cookie headers.
HAP_MEMBER(Parse, verb1, "+", "pure")
```

| Declaration | Meaning |
| --- | --- |
| `HAP_MEMBER` | A public name with its signature, catalog stage and access role. Its implementation can use private services. |
| `HAP_ADAPTER` | The same declaration with a matching `native.module.Member` entry. The Hapanta equation may validate or transform arguments before calling that entry. |
| `HAP_MODULE` | The single public path and the implementation stem for the following declarations. For example, `HAP_MODULE(std.ldap.dn, ldapdn)` selects `ldapdn.hap`. |

Write one declaration per line. Keep module sections together. Use `verb1` or `verb2` for ordinary equations, `request1` or `request2` for requests and `form` or `constant` for named values. The package path determines the owner. The [contract table](../catalog/README.md) records the guarantees and dependencies of each group of related operations.

Check the stem against other packages’ `exposes` lists, including helpers with no public declaration. The [workspace reader](../../../compiler/workspace/library.cpp) rejects a public stem owned elsewhere even if the package paths differ. The declaration reader also rejects duplicate public paths and stems, empty blocks and a child module that hides a constant on its parent.

Private runtime services belong in [providers.def](../../../common/providers.def). The [build](architecture.md#from-declarations-to-installed-names) derives the compiler and native tables from the local files. Never edit generated copies under the build directory.

## Library Markdown layout

Put a task guide in `docs/library/guides/<group>/<topic>.md`. Use the first directory of the [owning package](../packages.md) for `<group>`. For a task that crosses groups, choose the group where the reader starts and link to related guides. Keep one copy of each example. For instance, [broker and RPC providers](../guides/messaging/brokers.md) also covers database adapters.

Start with a unique title, a navigation line and a short description of the task. Use the actual public family and package group in the two index links. This example shows the default layout for a page in `guides/web/`.

```markdown
# Read an HTTP request

[Library](../../README.md) · [Guides](../README.md) · [std.http](../../modules.md#http) · [Web packages](../../packages.md#web)

Describe the input, the result and any grant the caller needs.

## Parse a request

Show a small working example and its expected result.

## Handle incomplete input

Explain the result tag, the boundary that produces it and how to continue.
```

Choose headings for the reader's tasks. Add a table for options or result tags only when it makes them easier to compare. Put runnable examples in `hapanta` fences. State the edition for trial APIs, and distinguish operations on values from requests that need host access. See the [testing guide](../guides/development/testing.md) for an example.

| Page | Navigation and contents |
| --- | --- |
| [Library home](../README.md) | Link each guide from the [task index](../guides/README.md). Keep the module, package and installed source indexes at the root. |
| [Module index](../modules.md) and [package index](../packages.md) | Keep introductions outside the generated regions. Edit module descriptions in `public.def` and package metadata in the manifests. |
| [Contract pages](../catalog/README.md) | Start with Library and Catalog. Keep the slice table and its behavioral guarantees together. Link to longer walkthroughs in the package guides. |
| [Maintenance pages](README.md) | Start with Library and Maintenance. Describe the change, how to verify it and what to inspect on failure. |

The [guide staging script](../../../cmake/StageGuides.cmake) preserves guide paths and omits `catalog/` and `maintainers/`. Each build configuration records the SHA-256 digest of each page after link rewriting. The next build moves unchanged copies of removed pages under `CMakeFiles/retired-guides`. Local additions and edited copies of removed pages stay in place. Put links to checkout-only files on a separate line ending in `<!-- checkout -->`. When moving a page, update links in `public.def`, the [example runners](../../../compiler/tests/app/guides_test.go) and other Markdown files. Run the [documentation checks](../../publishing.md#check-changes-across-the-documentation) and all `standard.guides` groups after rebuilding.

## Check a change

While another package is being edited, run `hapanta run tools/publisher --grant argv --grant stdout --grant files=read:. -- -contracts std.http.cookie` from the checkout. Use your module path or a directory family such as `hapanta/web/http/state`. This previews the derived contract rows for the selected modules and checks the slices they use. An unrelated module can still be missing its own rows. Finish with the full checks below once the combined declarations and contract rows are ready.

```powershell
cmake --build --preset verify --target hapanta
$hap = (Get-Command hapanta).Source
& $hap run tools/publisher --grant argv --grant stdout --grant files=manage:. --grant "spawn=$hap" -- -write "$PWD"
cmake --build --preset verify --target standard_sources
& $hap run tools/publisher --grant argv --grant stdout --grant files=read:. --grant "spawn=$hap" -- -index "$PWD"
& $hap test tools/publisher/workspace.hap --profile release --jobs 2
& $hap test tools/publisher/workspace.hap --profile dev --jobs 2
ctest --preset verify -R "^standard[.](catalog|dependencies|sources|guides([.].*)?|cases[.]web([.]reference)?)$"
```

The example selects the web suites. Replace `web` with the affected test families and include the callers reported by `-impact`. The first build updates the local manifest graph. The second stages the regenerated guides. Running with `-index` reports drift and leaves the checkout unchanged. Review generated changes with the source. When concurrent edits touch the same index, combine the declarations and contract rows first, then regenerate. A change to a `needs` edge and a change to the public `Uses` column answer different questions. Review both.

The [tests](checks.md) also cover application permissions and provider selection. Keep the tests for optimization plans when extracting a helper. For example, the [JSON writer](../../../library/packages/formats/json/writer.hap) reduces escaped fragments with the shared [boxed append operation](../../../library/packages/core/boxes/chunks.hap). Keeping the map and reduction together lets the compiler combine them into one byte expansion.

See [running and adding library tests](../../../library/tests/README.md) for the case directories and the integration fixtures.

## Regression examples by contract

| Contract | Examples and integration checks |
| --- | --- |
| [Values](../catalog/values.md) | [Numbers and bytes](../../../library/tests/cases/math/numbers.hap) · [Text and paths](../../../library/tests/cases/text/unicode.hap) · [Time](../../../library/tests/cases/time/clock.hap) · [Calendar](../../../library/tests/cases/time/calendar.hap) · [Random streams](../../../library/tests/cases/development/property-tests.hap) |
| [Arrays](../catalog/arrays.md) | [Axes](../../../library/tests/cases/core/arrays.hap) · [Keys and tables](../../../library/tests/cases/core/collections.hap) · [Structures](../../../library/tests/cases/core/structures.hap) · [Sparse arrays](../../../library/tests/cases/math/sparse.hap) · [Solvers](../../../library/tests/cases/math/algebra.hap) |
| [Indexes and streams](../catalog/arrays.md#range-indexes-and-stream-summaries) | [Range queries](../../../library/tests/cases/core/range-indexes.hap) · [Text searches](../../../library/tests/cases/core/substring-indexes.hap) · [Snapshots](../../../library/tests/cases/core/branching.hap) · [R-tree](../../../library/tests/cases/math/rtree.hap) · [Summaries](../../../library/tests/cases/core/streaming-summaries.hap) · [Independent models](../../../compiler/tests/app/collection_indexes_test.go) |
| [Learning and differentiation](../catalog/arrays.md#learning-and-differentiation) | [Derivative products](../../../library/tests/cases/math/autodiff.hap) · [ML cases](../../../library/tests/cases/ml) · [Independent calculations](../../../compiler/tests/app/machine_learning_test.go) |
| [Model files](../catalog/formats.md#model-files) | [ONNX](../../../library/tests/cases/formats/onnx.hap) · [GGUF](../../../library/tests/cases/formats/gguf.hap) · [SafeTensors](../../../library/tests/cases/formats/safetensors.hap) · [Wire fixtures](../../../compiler/tests/app/model_formats_test.go) |
| [Graphs](../catalog/arrays.md#graphs-and-spatial-indexes) | [Representations](../../../library/tests/cases/math/graph.hap) · [Paths](../../../library/tests/cases/math/paths.hap) · [Signed paths](../../../library/tests/cases/math/graph-cycles.hap) · [Network structure](../../../library/tests/cases/math/graph-structure.hap) · [KD-trees](../../../library/tests/cases/math/spatial.hap) · [Independent checks](../../../compiler/tests/app/graphs_test.go) |
| [Publishing and markup](../guides/formats/publishing.md) | [Office documents](../../../library/tests/cases/formats/publications.hap) · [Markup](../../../library/tests/cases/formats/markup.hap) · [Typesetting](../../../library/tests/cases/formats/typesetting.hap) · [Independent readers](../../../compiler/tests/app/publishing_formats_test.go) |
| [Formats](../catalog/formats.md) | [JSON and CSV](../../../library/tests/cases/formats/json-csv.hap) · [URI references](../../../library/tests/cases/network/uri.hap) · [CLI and configuration](../../../library/tests/cases/application/cli.hap) · [Formatting](../../../library/tests/cases/text/formatting.hap) |
| [Encodings](../catalog/encodings.md) | [Compression streams](../../../library/tests/cases/compression/streams.hap) · [Image formats](../../../library/tests/cases/media/images.hap) · [Pixels](../../../library/tests/cases/media/pixels.hap) · [Sound](../../../library/tests/cases/media/sound.hap) · [Video](../../../library/tests/cases/media/movies.hap) · [Graphics](../../../library/tests/cases/graphics/drawing.hap) |
| [Execution](../catalog/execution.md) | [Streams](../../../library/tests/cases/concurrency/streams.hap) · [Tasks and channels](../../../library/tests/cases/concurrency/tasks.hap) · [Files](../../../library/tests/fixtures/system/files.hap) · [Archives](../../../library/tests/cases/system/containers.hap) · [Processes](../../../library/tests/fixtures/system/process.hap) · [Language server](../../../tools/lsp/README.md) · [Debug adapter](../../../tools/dap/README.md) |
| [Services](../catalog/services.md) | [Store](../../../library/tests/cases/core/collections.hap) · [HTTP](../../../library/tests/cases/web/http.hap) · [SQL](../../../library/tests/fixtures/storage/sql.hap) · [Cryptography](../../../library/tests/cases/security/crypto.hap) · [Database providers](../../../library/tests/cases/storage/providers.hap) |
| [Protocols](../catalog/protocols.md) | [Addresses](../../../library/tests/cases/network/addresses.hap) · [Telemetry](../../../library/tests/cases/network/telemetry.hap) |
| [Local networking](../guides/network/local.md) | [Grant and lifetime checks](../../../compiler/tests/app/network_scopes_test.go) · [DHCP and discovery](../../../compiler/tests/app/network_discovery_test.go) |
| [Remote access](../guides/network/remote.md) | [SSH and subsystems](../../../compiler/tests/app/network_remote_test.go) · [File transfers](../../../compiler/tests/app/network_transfers_test.go) · [File shares](../../../compiler/tests/app/network_filesystems_test.go) |
| [Management](../guides/network/management.md) | [Agent and HTTP service](../../../compiler/tests/app/network_management_test.go) · [Industrial peers](../../../compiler/tests/app/network_industrial_test.go) |
| [Coordination](../guides/network/coordination.md) | [Raft transitions](../../../library/tests/cases/network/raft.hap) · [Membership](../../../library/tests/cases/network/membership.hap) · [Wire peer](../../../compiler/tests/app/network_coordination_test.go) |
| [Conversations](../guides/messaging/chat.md) | [XMPP](../../../compiler/tests/app/network_xmpp_test.go) · [Matrix](../../../compiler/tests/app/network_matrix_test.go) · [SIP and SRTP](../../../compiler/tests/app/network_telephony_test.go) |
| [RPC](../guides/messaging/rpc.md) | [Binary RPC peers](../../../compiler/tests/app/network_rpc_test.go) · [Connect](../../../compiler/tests/app/network_connect_test.go) · [Protocol guide listings](../../../compiler/tests/app/network_guides_test.go) |
| [Observability](../guides/application/observability.md) | [Collector and coding boundaries](../../../compiler/tests/app/network_observability_test.go) · [Exposition](../../../library/tests/cases/application/prometheus.hap) |
| [Messaging](../catalog/messaging.md) | [Broker frames](../../../library/tests/cases/messaging/brokers.hap) · [Provider switching](../../../library/tests/cases/messaging/providers.hap) · [Integration tests](../../../compiler/tests/app/infrastructure_providers_test.go) |
| [Web](../catalog/web.md) | [HTTP wire format](../../../library/tests/cases/web/http-wire.hap) · [Web providers](../../../library/tests/cases/web/providers.hap) |
| [Practice](../catalog/practice.md) | [Suites](../../../library/tests/cases/development/suites.hap) · [Expectations](../../../library/tests/cases/development/expectations.hap) · [Properties](../../../library/tests/cases/development/property-tests.hap) · [Timing](../../../library/tests/cases/time/clock.hap) · [Logs and traces](../../../library/tests/cases/application/telemetry.hap) |
| [Application](../catalog/application.md) | [Supervision](../../../library/tests/cases/application/startup.hap) · [Forms](../../../library/tests/cases/web/forms.hap) · [Transactions](../../../library/tests/cases/storage/database.hap) · [Jobs](../../../library/tests/cases/application/jobs.hap) · [Ingestion](../../../library/tests/cases/data/pipeline.hap) |
| [Backend](../catalog/backend.md) | [Service assembly](../../../library/tests/cases/web/framework.hap) · [Routes and authorization](../../../library/tests/cases/web/backend.hap) · [Descriptors](../../../library/tests/cases/web/contracts.hap) |
| [Interfaces](../catalog/interfaces.md) | [Widgets](../../../library/tests/cases/ui/widgets.hap) · [Rendering and charts](../../../library/tests/cases/ui/views.hap) · [Tables](../../../library/tests/cases/ui/rows.hap) · [Desktop](../../../library/tests/cases/ui/window.hap) · [Forms](../../../library/tests/cases/web/site.hap) |
