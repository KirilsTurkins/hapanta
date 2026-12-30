# Build a workspace

[Guides](README.md) · [Packages and releases](packages.md) · [Manifest rules](../specification/06-modules.md#manifest-language)

A workspace has a build tool as soon as it has a `workspace.hap`. Start in a fresh directory with the [CLI starter](starters/README.md).

```sh
hapanta new cli orchard
cd orchard
hapanta build --list
hapanta build --plan
hapanta build --jobs auto
hapanta build
hapanta verify
```

The CLI starter has two [project tasks](starters/README.md#choose-a-starting-point), `test-commands` and `preview-help`. The listing explains both tasks alongside the built-in commands and profiles.

The plan shows two libraries and an application that needs both. The first build checks the libraries and writes the application to `.hapanta/build/main` (`main.exe` on Windows). Run it with `--version` to see `1`. On the second build all three steps should say `up-to-date`. Verification still runs the checks and assertion tests.

With no path, these commands search upward from the current directory and use the nearest workspace. From a member subdirectory, `hapanta build` still builds the workspace. An explicit `hapanta build .` selects the package in the current directory if one exists. At a root with both manifests, workspace options such as `--plan`, `--list` and `--target` select the workspace. Use `hapanta build path/to/workspace.hap` to select a workspace unambiguously.

## Choose the work

| Command | Effect |
| --- | --- |
| `hapanta workspace --json` | Read package identities, aliases, declared library releases, profiles and tasks. |
| `hapanta build --list` | List available targets and profiles without restoring dependencies. |
| `hapanta check` | Check application entries and exposed library interfaces. A tests-only package gets its test module checked. |
| `hapanta test` | Compile and run declared assertion tests and default `tests.hap` files. An empty selection is an error. |
| `hapanta build` | Check exposed modules and build the local applications whose inputs changed. |
| `hapanta verify` | Check, then test, then build. A workspace without tests can still be verified. |
| `hapanta clean --plan` | Preview the managed files eligible for cleanup in this profile. |

Choose packages by the `name` in `package.hap`. Repeat `--package` to take the union. The planner includes each package's local dependencies. Add `--dependents` to select its consumers too. The reverse search starts at the packages you requested, so a shared helper does not pull in unrelated siblings.

```sh
hapanta check --package local/orchard/commands
hapanta build --package local/orchard/commands --dependents --plan
hapanta test --package local/orchard
```

By default, `--jobs auto` runs up to four ready steps at a time, limited by the hardware concurrency reported by the host. Use `--jobs 1` for serial execution or choose a worker count from 1 to 64. A failure stops new work by default. With `--keep-going`, independent branches finish and blocked steps report which prerequisite failed. The command still returns a failure status.

## Name a workflow

Replace the starter's `workspace.hap` with this record. Keep the directory name `orchard` in this walkthrough because the starter uses it in the package names.

```hapanta
⟨
    members: ["commands" ⋄ "terminal"],
    development: ⟨grants: ["argv" ⋄ "stdout" ⋄ "terminal"]⟩,
    profiles: [⟨name: "ci", base: "dev", cpu: "scalar"⟩],
    tasks: [
        ⟨name: "build-ci", action: "build", profile: "ci",
            packages: ["local/orchard"], description: "Build the CLI with scalar instructions."⟩ ⋄
        ⟨name: "pack-cli", action: "pack", depends: ["verify"],
            packages: ["local/orchard"], id: "org.example.orchard", version: "1.0.0",
            description: "Create a portable CLI release."⟩ ⋄
        ⟨name: "pack-commands", action: "library", depends: ["verify"],
            packages: ["local/orchard/commands"], version: "1.0.0",
            description: "Package the command parser as a source library."⟩ ⋄
        ⟨name: "package-all", depends: ["pack-cli" ⋄ "pack-commands"],
            description: "Verify the project and create application and library archives."⟩
    ]
⟩
```

```sh
hapanta build --list
hapanta build --target build-ci
hapanta build --target package-all --plan
hapanta build --target package-all --jobs auto
hapanta inspect-release .hapanta/build/main-1.0.0.hir --json
hapanta inspect-library .hapanta/build/commands/library-1.0.0.hlib --json
```

`build-ci` uses the declared `ci` profile, which inherits the [built-in `dev` settings](#profiles-and-reuse) and selects scalar code. Its output goes to `.hapanta/build-ci/`.

`package-all` runs `verify` once. When it succeeds, `pack-cli` and `pack-commands` can run in parallel. The unsigned application archive includes the declared resources and role names. Local grant settings stay on the development machine. The source library includes helpers reachable from its exposed modules. Both archives stay local. See [application distribution](../implementation/distribution.md) for deployment details.

Each task can have prerequisites in `depends`. An aggregate groups prerequisites under a `name`. Add a one-line `description` to any task to explain its purpose in `hapanta build --list`. Both `--list --json` and `hapanta workspace --json` include the description.

The built-in targets `build`, `check`, `test` and `verify` can also be prerequisites. Repeat `--target` to combine workflows. Shared steps execute once. Use `--package` with built-in targets and workflows that leave package selection open. A workflow with an explicit `packages` list fixes its scope.

| Action | Required settings and behavior |
| --- | --- |
| `build`, `check`, `test` | Optional `packages` selects local roots and their dependencies. Omitting it selects the whole workspace. |
| `pack` | One application in `packages`, an application `id` and an exact `version`. Produces `ENTRY-VERSION.hir`. |
| `library` | One or more library packages and an exact `version`. Produces `library-VERSION.hlib` in each member's output directory. |
| `run` | One application in `packages` and optional text arguments in `args`. Requires explicit execution permission. |

## Run a project tool

Build a module generator and an application that uses its output. Start in a new directory with two subdirectories, `generator` and `app`. Give each package its own manifest.

| File | Contents |
| --- | --- |
| `generator/package.hap` | `⟨name: "demo/gen", entry: "main.Main"⟩` |
| `app/package.hap` | `⟨name: "demo/app", entry: "main.Main"⟩` |

Save this as `workspace.hap` in the parent directory. The generator needs the [argument and file capabilities](../specification/27-editions.md#launch-capabilities).

```hapanta
⟨
    members: ["generator" ⋄ "app"],
    development: [⟨member: "generator", grants: ["argv" ⋄ "files"], files: "replace:."⟩],
    tasks: [
        ⟨name: "generate", action: "run", packages: ["demo/gen"]⟩ ⋄
        ⟨name: "assemble", action: "build", packages: ["demo/app"], depends: ["generate"]⟩
    ]
⟩
```

Save the generator in `generator/main.hap`. It writes one equation to `app/generated.hap` by default. An optional argument selects a path relative to the granted directory.

```hapanta
Destination args ←
    0 = ≢ args : "app/generated.hap"
    1 = ≢ args : args[0]
    ↯ "Expected at most one output path"

⎕ Main env ⇐
    ⟨replaced: _⟩ ↞ ⎕ env.files std.io.fs.ReplaceText ⟨path: Destination env.argv, text: "Value n ⇐ n + n\n"⟩
    0
```

Save the consumer in `app/main.hap`. Leave `app/generated.hap` absent so you can see which step creates it.

```hapanta
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print here.generated.Value 21
    0
```

Review the tool's source, its profile and the plan before allowing it to run. The plan shows its working directory, grants and arguments. In this example the tool can replace files anywhere beneath the workspace root.

```sh
hapanta build --target assemble --plan
hapanta build --target assemble --allow-run
./.hapanta/build/app/main
```

The plan leaves the file tree untouched. The build runs the generator and then compiles the consumer. Run `./.hapanta/build/app/main` (on Windows, `.\.hapanta\build\app\main.exe`) to print `42`.

Arguments go directly to the application. No shell is involved. A tool runs alone in the workspace root on every invocation. It can generate source files or resources for later steps. Declare the packages, entries and test modules before running the build. After a tool exits, the compiler reopens inputs and rejects changes to the task graph, manifests or resolved releases. A plan marks later work as deferred because the tool may change its inputs.

### Supply local arguments and permissions

When you select a single `run` task directly, use `--` to append literal arguments after its declared `args`. Use a separate `--grant` for each local capability. An explicit grant replaces the development binding for that role. These settings reach only the named task. Its prerequisites keep their own arguments and permissions.

```sh
hapanta build --target generate --plan --grant files=replace:app -- generated.hap
hapanta build --target generate --allow-run --grant files=replace:app -- generated.hap
```

Both commands restrict file replacement to `app/`. Passing `generated.hap` now selects the same file as the default invocation. Plans show the arguments and the names of explicitly granted roles. Keep secrets out of arguments. The [installer workspace](../../tools/installer/workspace.hap) uses this pattern to share one packager between its desktop and terminal targets.

## Profiles and reuse

`release` enables optimization and writes beneath `.hapanta/build/`. `dev` disables optimization. `debug` also enables native application checkpoints. Other profiles write beneath `.hapanta/build-NAME/`. Each output directory mirrors the member directory, so two applications can use the same entry name.

Set `--profile NAME` for the whole invocation. A task with its own `profile` uses that profile. A custom profile has a built-in `base` and a `cpu` ceiling of `native`, `scalar`, `sse2` or `max256`. The last two apply to x64. These are local code generation settings. `--no-opt` overrides optimization in the selected output directory.

Every invocation verifies the installed library closure offline. A successful build records the modules actually read by the compiler, their package manifests, the selected settings, resources and toolchain. It verifies the current file contents and output digest before reuse. Native results also depend on this host's execution domain and runtime. A timestamp change by itself does not invalidate a result.

- Rebuild normally after changing the source. Use `--force` when you intend to replace existing regular outputs, including edited or unmanaged files.
- Keep `.hapanta/` out of version control. Use `hapanta clean` to remove verified build products and their receipts. Cleanup preserves modified products and unrelated files. It leaves the dependency cache and `workspace.lock` intact.
- Use `hapanta clean --profile ci` to clean that profile. An explicit package selection includes its dependencies. Check the selection with `--plan` first.

## Use in CI

Commit the workspace file and any [dependency lock](packages.md#dependency-and-release-rules). Restore dependencies explicitly. Use `--offline` when the required archives are already cached.

```sh
hapanta fetch --locked --offline
hapanta verify --jobs auto --keep-going --json
```

`--plan --json` gives a read-only preview. Both reports use schema 1 and return `ok`, `workspace`, `targets`, `counts` and a dependency-ordered `steps` array. The one-based numbers in `needs` refer to earlier step IDs. Each step reports the action, package, profile, status and reason. Executed steps include elapsed milliseconds and an exit status. Test and tool logs are captured per step, with a 1 MiB limit.

Always check the process exit status. A failure before planning returns `ok: false` and an `error` at the top level. Once a plan exists, look for `error` on each failed step. A source error also includes a `diagnostic` with `file`, `message` and zero-based `line`, `column` and `utf16Column`. Editors can use the UTF-16 column directly.
