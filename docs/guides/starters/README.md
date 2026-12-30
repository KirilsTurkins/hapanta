# Start a project

[Guides](../README.md) · [Launch profiles](../../library/guides/application/host.md#choose-a-profile)

Choose a new directory. Each generated project includes a root `main.hap`, local packages, a configured `workspace.hap` and tests. The [starter tool](../../../tools/starters/README.md) runs offline.

```sh
hapanta new --list
hapanta new cli first
hapanta build first --list
hapanta test first/workspace.hap
hapanta run first
hapanta run first -- --help
```

The CLI starter opens a [terminal command picker](../../library/guides/ui/terminal.md) when launched interactively without arguments. Type `ver` and press Enter to run `--version`. Esc closes the picker. Arguments bypass it. With input or output redirected, a no-argument invocation prints plain help.

## Choose a starting point

Each starter defines two tasks in its own `workspace.hap`. Run `hapanta build --list` in the project directory for descriptions. Add `--plan` to a build command to see its steps without running them.

| Starter | What it builds | Focused check | Workflow |
| --- | --- | --- | --- |
| cli | Terminal application | [`test-commands`](../../../tools/starters/templates/cli/README.md) tests flags, usage errors and exit codes. | `preview-help` tests the commands and prints the actual help text. |
| desktop | Native desktop application | [`check-views`](../../../tools/starters/templates/desktop/README.md) checks the screens and their state. | `build-debug` runs the headless tests and builds an executable with debug checkpoints. |
| backend | HTTP service with identity and storage | [`test-services`](../../../tools/starters/templates/backend/README.md) exercises validation and revision rules. | `check-api` runs offline HTTP and service tests, then checks the controller contracts. |

For example, review and run the CLI help preview in the project created above. The second command needs `--allow-run` because it executes the application.

```sh
hapanta build first --target preview-help --plan
hapanta build first --target preview-help --allow-run
```

Use `hapanta new desktop studio` for a native window, or `hapanta new backend service` for an HTTP service. Follow the generated README to review migrations and enroll a development account. Applications can be tested without opening a native window or starting a listener.

Each generated [package](../../../tools/starters/templates/cli/package.hap) embeds the same SVG that appears in its README. The desktop starter also displays it on Windows. Replace `resources/app-icon.svg` with your own artwork before distribution unless you have permission to use the Hapanta mark. Rebuild to pick up the replacement.

## Follow an update

Create the backend starter in a fresh directory. Its tests run without a listener or a local account.

```sh
hapanta new backend service
hapanta build service --target check-api
```

Open [the test](../../../tools/starters/templates/backend/tests.hap) at `Edit`. A successful email change advances the revision from 2 to 3. The next phone change still supplies revision 2. Follow the stale request through these files.

1. [The controller](../../../tools/starters/templates/backend/controllers/users.hap) selects the phone field and combines the submitted value with the verified owner.
2. [The service](../../../tools/starters/templates/backend/services/users.hap) checks the revision before constructing a new row. The controller maps a conflict to HTTP 409.
3. [The repository](../../../tools/starters/templates/backend/repositories/users.hap) checks the revision again when writing. This protects the update if another client saves after the read.

The test retries with revision 3 and expects HTTP 200. To try the service with local storage, follow the [setup instructions](../../../tools/starters/templates/backend/README.md) in the generated directory.

## Explore the benchmarker suites

The suites live in the source checkout. Choose a size based on what you want to study.

| Suite | Start here | How to use it |
| --- | --- | --- |
| [Micro](../../../tools/benchmarker/suites/micro) | [Array kernels](../../../tools/benchmarker/suites/micro/array/array.hap) | Compare a mask, a grouped reduction and a prefix sum with their [input specifications](../../../tools/benchmarker/suites/micro/array/README.md). The benchmark driver supplies the arrays. |
| [Macro](../../../tools/benchmarker/suites/macro/README.md) | [Marketplace](../../../tools/benchmarker/suites/macro/marketplace/marketplace.hap) | Each program has a small sample, a test and a `Main` entry. Run one directly with Hapanta. |
| [Giga](../../../tools/benchmarker/suites/giga/README.md) | [Support desk workspace](../../../tools/benchmarker/suites/giga/hapanta/src/desk/workspace.hap) | Trace a ticket from the [HTTP controller](../../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/ticketController.hap) to [storage](../../../tools/benchmarker/suites/giga/hapanta/src/desk/repository/tickets.hap). The benchmarker sets up the service, database and clients. |

[Run the marketplace](../../../tools/benchmarker/suites/macro/README.md#run-the-marketplace) with Hapanta alone. Compare its receipts with the [request trace](../../../tools/benchmarker/suites/macro/marketplace/README.md#worked-example) to see how retries and refunds affect the balance. Timed comparisons need the [other toolchains](../../../tools/benchmarker/README.md#requirements).
