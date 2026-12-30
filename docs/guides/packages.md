# Build and consume a package

[Guides](README.md) · [Module rules](../specification/06-modules.md)

Move a calculation into a package when another application should be able to call it without knowing how it works. In this exercise a shop asks a pricing package for the cost of two lines. Only the shop writes to the console.

The following walkthrough assembles the packages by hand. Start in a new directory outside any existing workspace. Put `hapanta` on your path as in the [tour](tour.md). Create the two directories and keep the parent as your working directory.

```sh
mkdir prices
mkdir shop
```

## Give the calculation an owner

Save the following record as **`prices/package.hap`**. Give the package an owner-qualified name. A consumer will need that exact identity. Only the `invoice` module is exposed.

```hapanta
⟨name: "orchard/prices", exposes: ["invoice"]⟩
```

Save the calculation as **`prices/invoice.hap`**. For this example the caller supplies nonempty vectors of records, with an integer count and a price in cents. Field projection supplies a vector for each factor. Multiplication pairs the counts with their prices before the reduction.

```hapanta
Total lines ⇐ +/ lines.units × lines.price
```

The sharing arrow makes `Total` visible from another module. Add this test in **`prices/tests.hap`**. A sibling can use `here.invoice.Total` even though the test module itself stays private.

```hapanta
"Line totals are added in cents" ⊨
    order ← [⟨units: 1, price: 90⟩ ⋄ ⟨units: 2, price: 5⟩]
    (here.invoice.Total order) ≡ 100
```

Run `hapanta test prices/tests.hap`. This checks the calculation without a consumer or a workspace.

## Connect a consumer

Create **`workspace.hap`** in the parent directory. Its two strings name the local directories. The workspace supplies candidates for resolving dependencies.

```hapanta
⟨members: "prices"‿"shop"⟩
```

In **`shop/package.hap`** choose `cost` as a short local alias for `orchard/prices`. The price package need not know which alias its callers choose.

```hapanta
⟨name: "local/shop", needs: ⟨cost: "orchard/prices"⟩⟩
```

Save this script as **`shop/main.hap`**. In `cost.invoice.Total` the three components select the dependency alias, module and shared member. The toolchain supplies `std` for the whole workspace.

```hapanta
lines ← [⟨units: 2, price: 4⟩ ⋄ ⟨units: 3, price: 5⟩]
⎕ std.io.console.Print cost.invoice.Total lines
```

```sh
hapanta check shop/main.hap
hapanta run shop/main.hap
hapanta standard --used shop/main.hap
```

Expect `23` from the run, since two units at four cents and three at five cost eight plus fifteen. Look for `std.io.console.Print` in the last command's output. `cost.invoice.Total` comes from a workspace member and does not appear in the library inventory. This script uses the file entry directly. To run a directory as an application, give it an [entry and launch profile](../library/guides/application/host.md).

## Try a broken boundary

Change one thing at a time, repeat `hapanta check shop/main.hap` and restore the original before continuing. All four errors point to the call site in the shop. The message tells you which file to inspect first.

| Change | Diagnostic fragment | What still works |
| --- | --- | --- |
| In `invoice.hap` change `Total lines ⇐` to `Total lines ←` | `unbound name orchard/prices/invoice.Total` | Other equations in the same file can call the private declaration. |
| In the price manifest clear `exposes` to `[]` | `invoice is private to orchard/prices` | The sibling test still sees `here.invoice.Total`. |
| Rename the price package to `orchard/other` | `dependency orchard/prices missing` | Its own tests still work. The shop needs the exact package name. |
| Rename the alias `cost` in the shop manifest alone | `unknown qualified verb cost.invoice.Total` | A matching edit in the shop's source repairs the reference. |

When a module is hidden or the price package is renamed, try `hapanta check prices/tests.hap` before you restore the original. It still succeeds. The test and implementation share a package, so they do not depend on the shop’s alias or the modules exposed to consumers.

The [module rules](../specification/06-modules.md) cover cycles, private dependencies, module identity and package discovery. The compiler resolves these files locally. No registration or package download is involved.

## How to extend a dependency

A consumer owns its own equations. To add a discount, put a wrapper next to the caller, for example `Discounted lines ← 0 ⌈ (cost.invoice.Total lines) - 25`. The discount here applies once to the whole invoice. A per-line discount is a different policy. A caller that needs both can supply the price calculation as a verb.

For a complete example open the [shop module](../../compiler/tests/regression/workspace/shop/invoice.hap). `InvoiceFor` accepts a record whose `price` field contains a verb, binds it as `Price` and returns a new verb over a basket. `Retail` uses the original policy. `Net` subtracts 25 cents from each line and floors each charge at zero. The [consumer tests](../../compiler/tests/regression/workspace/shop/tests.hap) show the difference, including an empty basket and a prediction over twenty orders. From the repository root run the following.

```sh
hapanta test compiler/tests/regression/workspace/shop/tests.hap
```

For the sample two-line basket, `Retail` gives 750 and `Net` gives 700. Applying a single invoice discount to 750 would give 725. None of these choices changes another user's call to the original package.

## Add a library to an existing application

For a project created with `hapanta new cli orchard`, add a `prices/` directory with the package and module from the walkthrough. Preserve the existing members and development grants in `workspace.hap`.

```hapanta
⟨members: ["commands" ⋄ "terminal" ⋄ "prices"], development: ⟨grants: ["argv" ⋄ "stdout" ⋄ "terminal"]⟩⟩
```

Add the pricing package to the caller’s `needs` record using the same alias as above. Run `hapanta check workspace.hap` and `hapanta test workspace.hap`.

## Nest a package

To group the two packages from this guide, move `prices/` to `domain/prices/` and `shop/` to `apps/shop/`. Change the root workspace to list the new paths.

```hapanta
⟨members: "domain/prices"‿"apps/shop"⟩
```

From the workspace root, run `hapanta test domain/prices/tests.hap` and `hapanta run apps/shop/main.hap`. Expect the same passing test and the same result of `23`. Keep the two package names, the consumer's `cost` alias and every call to `cost.invoice.Total` unchanged. The compiler checks `apps/shop/workspace.hap` first and searches upward when it needs the price package. A second `workspace.hap` in `apps/` would take precedence. The [resolution rules](../specification/06-modules.md#local-resolution) explain which member paths are valid.

## Bundle a file with an application

In a new working directory, create `src/` and `resources/` side by side. Save the following entry in `src/main.hap`. The program checks for a resource named `greeting`, validates its UTF-8 bytes and displays the text.

```hapanta
⎕ Main env ⇐
    files ← "resources" ⍙ env
    ¬ files.exists : ⟨status: 1, diagnostic: "No resources"⟩
    item ← "greeting" ⍙ files.value
    ¬ item.exists : ⟨status: 1, diagnostic: "Missing greeting"⟩
    message ← "decoded" ⍙ std.text.FromUtf8 item.value
    ¬ message.exists : ⟨status: 1, diagnostic: "Expected UTF-8"⟩
    ⟨status: 0, help: message.value⟩
```

Save `Morning` in `resources/greeting.txt`, then build and run the executable.

```sh
hapanta build src/main.hap --resource greeting=resources/greeting.txt
./main
```

Replace the text with `Evening` and compare the executable with a fresh run.

```sh
./main
hapanta run src/main.hap --resource greeting=resources/greeting.txt
```

Expect `Morning`, `Morning` and `Evening`. Each build captures a copy. Use this for small, public defaults, templates or lookup tables that ship with the application. Keep credentials out of packaged resources. For files the user edits between launches, use a read grant and `std.io.fs.ReadBytes`. See [bundled resources](../specification/27-editions.md#bundled-resources) for name and byte rules.

### Read typed YAML settings

Using the same directory layout, save this file as `resources/application.yaml`.

```yaml
desk:
  name: Support
  watches: 4
```

Replace `src/main.hap` with this entry. The build supplies a resource named `settings`. The [YAML decoder](../library/catalog/formats.md#yaml) checks the structure and the unsigned byte range. The application then checks its own limit of 1 through 32.

```hapanta
⎕ Main env ⇐
    layout ← ⟨desk: ⟨name: text, watches: u8⟩⟩
    config ← "decoded" ⍙ layout std.formats.yaml.Decode env.resources.settings
    ¬ config.exists : ⟨status: 1, diagnostic: "Invalid application.yaml"⟩
    desk ← config.value.desk
    (desk.watches < 1u8) ∨ desk.watches > 32u8 : ⟨status: 1, diagnostic: "Expected 1 to 32 watches"⟩
    message ← desk.name , " allows " , (⍕ ⊥ desk.watches) , " watches"
    ⟨status: 0, help: message⟩
```

```sh
hapanta build src/main.hap --resource settings=resources/application.yaml --force
./main
```

The application prints `Support allows 4 watches`. Change `watches` to `99` and run `hapanta run src/main.hap --resource settings=resources/application.yaml`. The new build reports `Expected 1 to 32 watches` and exits with status 1. The compiled program still uses the four-watch setting.

## Follow a request across packages

The [support desk workspace](../../tools/benchmarker/suites/giga/hapanta/src/desk/workspace.hap) is a working example of a larger project. Its [settings module](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/settings.hap) parses [application.properties](../../tools/benchmarker/suites/giga/hapanta/resources/application.properties) once and supplies a watch limit for each connection. From the repository root, check the application and its two nested domain packages independently. These commands resolve local imports without starting a server or opening a database.

```sh
hapanta check tools/benchmarker/suites/giga/hapanta/src/desk/app
hapanta check tools/benchmarker/suites/giga/hapanta/src/desk/domain/tickets/ticket.hap
hapanta check tools/benchmarker/suites/giga/hapanta/src/desk/domain/watches/filter.hap
```

Follow a member reopening a resolved ticket.

1. The [application](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/main.hap) obtains the listener and calls `api.server.Serve`. Its [manifest](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/package.hap) names just one dependency. The [API](../../tools/benchmarker/suites/giga/hapanta/src/desk/api/package.hap) exposes `server`. Its [server](../../tools/benchmarker/suites/giga/hapanta/src/desk/api/server.hap) accepts two connections and dispatches each request to a module exposed by the [controller package](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/package.hap).
2. The [ticket controller](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/ticketController.hap) uses `here.router.Route` within the package and `security.tokens.Verify` across a package boundary. The [request reader](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/request.hap) uses `Content-Type` to select the JSON or XML decoder. Both return the form described by [`tickets.command.Form`](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/tickets/command.hap). The same command rules validate the revision and operation number before `service.workflow.Mutate`.
3. The [workflow](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/workflow.hap) begins a transaction, loads the ticket in the caller's tenant and verifies ownership. The [ticket module](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/tickets/ticket.hap) computes the next ticket without I/O. It resets the agent, returns the ticket to the open queue and advances its revision.
4. The [ticket repository](../../tools/benchmarker/suites/giga/hapanta/src/desk/repository/tickets.hap) updates only the expected revision. The [event repository](../../tools/benchmarker/suites/giga/hapanta/src/desk/repository/events.hap) records the action. If the operation number already exists, the workflow rolls back both writes. The [response module](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/response.hap) maps the failure to HTTP 409 and uses the caller’s `Accept` header to select JSON or XML.

A second client can send `PUT /v1/watches/10` during that transaction. The [watch controller](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/watchController.hap) shares token verification with the ticket controller. It validates the rule with the [nested filter module](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/watches/filter.hap), then calls the [subscription service](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/subscriptions.hap) with the connection's map and returns the updated map to the server. Neither controller imports a repository directly.

The [project guide](../../tools/benchmarker/suites/giga/README.md#project-layout) links the matching modules in C, C++, Rust, Go and Java. To run the application against its request dataset, follow the [H2 setup](../../tools/benchmarker/suites/giga/README.md#h2-setup).

## Build a complete workspace

Pass `workspace.hap` to select the whole workspace. A directory with its own `package.hap` selects that package by default. When both manifests are present, options such as `--plan` and `--target` select the workspace. To check a standalone script such as `shop/main.hap` without a declared entry, pass the file itself.

- `hapanta check workspace.hap` validates the dependency graph, exposed library modules and declared application entries.
- `hapanta test workspace.hap` runs each local package's declared test module or its default `tests.hap` when present. A missing declared module fails the run. Packages without tests are skipped.
- `hapanta build workspace.hap` checks the libraries and compiles declared applications. Editing a local library requires no publication step. The default output tree mirrors package directories under `.hapanta/build/`, so two applications can both use `main.hap`.

These commands work offline once you have fetched external libraries. Follow the [build walkthrough](builds.md) to verify a full application, inspect a plan, define named workflows and clean build products.

## Dependency and release rules

Keep the library in `members` while you develop it alongside the shop. Every edit to `prices/invoice.hap` is visible on the next build. When a different project needs a stable copy, choose a release version once. Run the following in the original walkthrough directory containing `prices` and `shop`.

```sh
hapanta check prices
hapanta test prices
hapanta build prices --library 1.5 -o prices.hlib
hapanta inspect-library prices.hlib
```

The build checks every exposed module as an import and prints a SHA-256 digest. Each exposed module must share at least one declaration with `⇐`. Keep executable top-level expressions in a separate application module. The `.hlib` is a **readable source archive**. It contains entire reachable source files, including private declarations and comments in those files. Review them before sharing. The compiler includes reachable local helper packages privately and records exact external dependencies. Unrelated files, credentials in development profiles and separate test modules outside the import graph stay behind. The consumer compiles the library with its application, preserving cross-package optimization and host tuning.

Use `hapanta inspect-library prices.hlib --json` to audit the exact archive before sharing it. Check the package names and every module, including the private ones. The report includes the SHA-256 digest and size of each source file, plus the release pins for any external dependencies. Inspection works offline and leaves the workspace untouched. A local digest identifies the bytes you inspected. Verify it against an independently trusted publisher when accepting an archive from someone else.

Check the license for each included module, data table and private helper. A standalone `LICENSE` or `NOTICE` file beside a module stays outside the source archive. Ship the applicable license texts and attributions alongside `prices.hlib` and keep any required headers in the source. See [what to redistribute](../licensing.md#what-to-redistribute) for Hapanta components.

To publish, enable [immutable releases](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases) in your GitHub repository. Prepare a draft tagged `v1.5`, attach `prices.hlib` and the accompanying notices, then publish it. The CLI writes the asset locally. Publishing to GitHub remains a separate action under your control.

In another workspace, keep the same `cost: "orchard/prices"` alias in `shop/package.hap`. Replace the local member with the published asset in `workspace.hap`. These names and URLs are illustrative. Substitute your own repository, package and asset.

```hapanta
⟨members: ["shop"],
    libraries: [
        ⟨name: "orchard/prices",
         release: "https://github.com/orchard/prices/releases/download/v1.5/prices.hlib"⟩
    ]⟩
```

```sh
hapanta workspace --json
hapanta fetch
hapanta check shop/main.hap
hapanta run shop/main.hap
```

The release must be published and immutable. Public releases work without credentials. The asset name and URL must match [GitHub's metadata](https://docs.github.com/en/rest/releases/releases). To pin the very first download independently, add `sha256` to the library record using the 64 lowercase hexadecimal digits from the publisher. A checksum alone cannot turn a mutable release into an acceptable one.

**Commit `workspace.hap` and `workspace.lock`.** Ignore `.hapanta/`. Generated projects include a `.gitignore` for that directory and local build outputs. The lock lists each direct and transitive release once, with its exact asset URL and digest. The cache stores verified archives and readable module files. A clean checkout can restore from the lock. A machine with the archives already cached can rebuild the source view offline.

| Task | Command |
| --- | --- |
| Review package names, aliases and direct releases without network access | `hapanta workspace --json` |
| Resolve changed declarations and write the lock after verification | `hapanta fetch` |
| Restore a checkout in CI and refuse lock changes | `hapanta fetch --locked` |
| Read a private release with a token supplied by the caller | `hapanta fetch --github-auth` |
| Restore cached copies without contacting GitHub | `hapanta fetch --offline --locked` |
| Request machine-readable results for an IDE | `hapanta fetch --locked --json` |

Ordinary checks, builds, runs and inspections stay offline. Fetching never executes library code. An IDE can read `workspace --json` and offer a restore when a dependency is missing. The package rows include `name`, `directory`, `exposes`, `needs` and any declared `entry` and `tests` modules. Every JSON response has `schema` and `ok`. A failed operation exits nonzero and includes `error`. A source diagnostic also reports the file and zero-based line, scalar column and UTF-16 column.

### Private repositories

The release declaration and lock are the same for public and private repositories. Pass `--github-auth` to `hapanta fetch` to opt in. Have the IDE or CI secret store set `HAPANTA_GITHUB_TOKEN` **only for the fetch process**. Grant read access to repository contents for the required repositories, including private transitive dependencies. See [GitHub's asset permissions](https://docs.github.com/en/rest/releases/assets#get-a-release-asset) and [credential guidance](https://docs.github.com/en/rest/authentication/keeping-your-api-credentials-secure).

Use `hapanta fetch --locked --github-auth --json` in CI. A cache hit needs no credential. An uncached release uses the token only on `api.github.com`. Asset redirects receive no authorization header. Leave secrets out of the URL, command line, workspace, lock and later build or test processes. Protect both the local source cache and any CI cache containing private code. The lock exposes repository names and release URLs to anyone who can read the project.

### Update a dependency

**Upgrades are explicit.** Change the one release URL, update any explicit digest, run `hapanta fetch`, review the lock diff and test the consumers. `v1.5` cannot select `v1.5.0` or `v3.5`. If two libraries require conflicting releases of one name, the diagnostic identifies the requesters and both URLs. Choose releases with the same dependency. A different local alias cannot resolve this conflict. If another process edits the selected releases or lock during a restore, review the new contents and retry.

Pin the toolchain and local repository revision in CI as well. The toolchain supplies the standard library. The workspace lock covers external source dependencies. For source-free application distribution use [application HIR](../implementation/release-format.md) or a [single executable](../implementation/launcher.md).
