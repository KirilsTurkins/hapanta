# Project starters

Run from the repository root with Hapanta on PATH. Pick one command and a new directory.

```sh
hapanta new cli my-command
hapanta new desktop my-window
hapanta new backend my-service
```

`hapanta new --list` lists the installed templates. For examples with sample data, run a [macro program](../benchmarker/suites/macro/README.md) from the checkout. The [micro cases](../benchmarker/suites/micro) focus on individual operations. The [Giga support desk](../benchmarker/suites/giga/README.md) shows a multi-package HTTP application.

Each template is a complete workspace. The generator renames local packages, dependency aliases and task selectors together, adds the shared build exclusions and provisions the backend's operator files. It writes into a temporary directory and moves the result into place only if the destination is free.

- [CLI](templates/cli/README.md) shares its options between a searchable [terminal picker](../../docs/library/guides/ui/terminal.md) and direct command-line arguments.
- [Desktop](templates/desktop/README.md) separates navigation state from the window and views.
- [Backend](templates/backend/README.md) wires HTTP contracts, access policy, services and database operations.

Run `hapanta build --list` in the new directory to see the [starter's tasks](../../docs/guides/starters/README.md#choose-a-starting-point). Each task has a short description in `workspace.hap`. Use `hapanta verify` for the whole workspace.

All three starters use the [Hapanta icon](../../assets/hapanta-icon.svg) in their README and bundle it as `env.resources.icon`. The desktop window also uses it on Windows. To rebrand the project, replace `resources/app-icon.svg` and rebuild. The mark is excluded from the starter code license.

The generator includes `HAPANTA-NOTICES.txt` for the starter, README and runtime components. Keep it with redistributed material. Choose a license for your own additions separately. The [license guide](../../docs/licensing.md) covers native applications and launchers.

## Working on the tool

The [catalog](catalog/choices.hap) selects a template and [rewrites its package names](catalog/manifest.hap). The [generator](generation/project.hap) stages [source files](generation/sources.hap) and [notices](generation/notices.hap) with `std.io.fs` before moving the finished project into place.

Use `check-generation` to check selection and manifest rewriting before writing a project. With `--target list-templates --allow-run`, the [workspace](workspace.hap) lists the available starters.

```sh
hapanta check tools/starters/workspace.hap
hapanta build tools/starters/workspace.hap --target check-generation
hapanta test tools/starters/workspace.hap
hapanta run tools/starters -- cli my-command
hapanta test my-command/workspace.hap
```

Run from the checkout root and choose an unused relative destination outside the workspace cache. The final directory name becomes part of a package name and can include spaces and Unicode. Quotes and control characters are rejected. To exercise all three templates in both compiler modes, run `test starters` with the [tool builder](../builder/README.md#quick-start). The installed command bundles the selected template as read-only resources and limits file access to the destination parent.
