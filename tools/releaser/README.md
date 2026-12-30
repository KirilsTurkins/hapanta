# Publish a Hapanta release

[All tools](../README.md) · [Benchmarker](../benchmarker/README.md) · [Specification publisher](../publisher/README.md) · [Installer](../installer/README.md)

Hapanta publishes mutable toolchain releases. For the [initial release](#publish-the-initial-commit), use the first commit on `main`. For subsequent releases, run the [Hapanta releaser](main.hap) on the Windows x64 benchmark host from a clean `promote/<name>` branch that contains the current `origin/main`. Keep that checkout on the promotion branch until publication finishes. The [release sequence](domain/version.hap) comes from GitHub.

## Before the first release

- Put a working [Hapanta compiler](../../README.md#build-and-run), Git for Windows, GitHub CLI, CMake and the [benchmark toolchains](../benchmarker/README.md#requirements) on PATH. Set up [H2](../benchmarker/suites/giga/README.md#h2-setup) and the [publication fonts](../../docs/publishing.md#fonts-and-other-options). Reserve the machine for the full benchmark.
- Authenticate Git and `gh` for the same GitHub account. The tool reads the fetch and push URLs of `origin` and requires both to identify one GitHub repository. The account needs push and pull request merge access. Its token needs Contents and Pull requests write access, plus Administration, Actions, Checks and Commit statuses read access.
- Leave [immutable releases](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases) disabled for the compiler distribution. Published `.hlib` dependencies follow [separate rules](../../docs/guides/packages.md#dependency-and-release-rules). The releaser requires a public repository for a normal promotion or a private repository for a [rehearsal](#publish-a-mutable-test-in-a-private-repository). It never changes these settings. Enable GitHub Actions for the [native workflow](../../.github/workflows/native.yml) on all four runner types. Promotions also require merge commits.

## Publish the initial commit

1. Run the [full benchmark](../benchmarker/README.md#run-a-comparison) on a quiet host. Check the [release documentation](../../docs/publishing.md#check-the-release-documentation) and generate both specification editions with the measured compiler.
2. Commit the reviewed source and benchmark results as `release(hapanta 1)` on `main`. Push only this branch. The native workflow retains the tested installers for both `release(hapanta …)` and `promote(hapanta …)` pushes. A root commit has no earlier compiler for the comparison job.
3. Download the four installers from the native workflow for that commit. Check the workflow result and each artifact digest. Prepare the [release contents](#release-contents) using the initial commit as the source archive revision.
4. With immutable releases disabled, create a draft for `hapanta-1` targeting the full commit ID. Verify all eight filenames and digests before publishing. Confirm the tag points to the initial commit and GitHub reports `immutable: false`.

## Promote

Before starting the promotion, [check the release documentation](../../docs/publishing.md#check-the-release-documentation) on the candidate branch. The promotion generates the final measurements and specification with the release compiler.

In x64 Developer PowerShell for Visual Studio 2022 at the checkout root, select Git Bash and grant the environment variables needed by the build tools. Use `usr\bin\bash.exe` so Visual Studio’s `link.exe` stays first on PATH. The `bin\bash.exe` wrapper puts the Git file-link utility ahead of the MSVC linker. The [process adapter](local/process.hap) uses Bash to enter the checkout and forward individual arguments. The GitHub CLI uses its saved login. The commands here prepare the arguments for both types of release.

```powershell
$gitRoot = Split-Path -Parent (Split-Path -Parent (Get-Command git.exe).Source)
$bash = Join-Path $gitRoot 'usr\bin\bash.exe'
$vars = @(
    'PATH,PATHEXT,SystemRoot,SystemDrive,COMSPEC,TEMP,TMP,USERPROFILE,HOME,HOMEDRIVE,HOMEPATH',
    'APPDATA,LOCALAPPDATA,ProgramData,ProgramFiles,ProgramFiles(x86),ProgramW6432',
    'USERNAME,USERDOMAIN,SSH_AUTH_SOCK,GH_CONFIG_DIR,PROCESSOR_IDENTIFIER,NUMBER_OF_PROCESSORS',
    'INCLUDE,LIB,LIBPATH,VCToolsInstallDir,WindowsSdkDir,WindowsSDKVersion',
    'JAVA_HOME,H2_JAR,GRADLE_USER_HOME,CARGO_HOME,RUSTUP_HOME,RUSTC,GOROOT,GOPATH,GOCACHE'
) -join ','
$release = @('run', 'tools/releaser', '--grant', "spawn=$bash", '--grant', "env=$vars", '--', $PWD.Path)
```

Inspect a public promotion first. For a [private rehearsal](#publish-a-mutable-test-in-a-private-repository), use the test commands below.

```powershell
hapanta @release --plan
```

The default `--plan` mode checks push access, merge settings, the native workflow and release settings. If GitHub returns 404 for the [immutable release setting](https://docs.github.com/en/rest/repos/repos#check-if-immutable-releases-are-enabled-for-a-repository), check your Administration read access. The tool requires explicit confirmation that immutability is disabled. When the branch is ready to merge, use the same PowerShell session and checkout.

```powershell
hapanta @release --publish
```

1. The tool finds the highest published whole-number Hapanta release across all pages. After `hapanta 1` it selects `hapanta 2` with the tag `hapanta-2`. Drafts and prereleases do not advance the sequence. A conflicting draft or existing tag stops publication.
2. It locks the checkout, updates [VERSION.txt](../../VERSION.txt), builds the Release compiler under `build/releaser/toolchain` and runs the full [benchmark target](../../cmake/Benchmarker.cmake). Each build step has a one-hour process budget. The releaser checks the measured compiler digest, its version and the next release number again before committing. The promotion commit includes the release number in its subject, for example `promote(hapanta 2)`. Only the version and [benchmark results](../benchmarker/results/report.md) can enter that commit. The number also drives `hapanta --version`, the companion tools and the language revision in HIR packages.
3. It runs the publisher with the measured compiler in a fresh directory. It checks the language revision, saves both verified editions under `build/releaser/<promotion commit>` and records their SHA-256 digests. Generated editions stay out of Git. The tool pushes the exact commit and opens or reuses the same-repository pull request into `main`.
4. The tool waits for the native workflow, all check runs and commit statuses for that head. Branch rules and required reviews still apply. It checks the source branch, base, version and release policy again, then asks GitHub to merge that exact head. It verifies the merge parents and tree.
5. The tool waits for the `main` build of the actual merge commit and checks each downloaded installer against its Actions digest. It creates a draft targeting the merge commit and uploads the assets. The release becomes available to repository readers only after all eight names and SHA-256 digests match. The tool checks that the published release is mutable and verifies the tag commit.

## Publish a mutable test in a private repository

For a private rehearsal, add `--mutable-test` to the same commands. The first command checks the repository. The second runs the full promotion, merges into `main` after CI passes and **publishes a real numbered release**. This consumes the next release number in that repository.

```powershell
hapanta @release --plan --mutable-test
hapanta @release --publish --mutable-test
```

The releaser checks that the repository is private and immutable releases are disabled before committing, pushing, merging, creating a draft and publishing. It never changes these settings. To [resume](#recover-an-interrupted-promotion), use `hapanta @release --resume --mutable-test`.

Use this mode when you need to reuse a tag after a rehearsal. GitHub [reserves an immutable release tag](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases) even if the repository is deleted and recreated under the same name.

## Release contents

The [asset collector](release/assets.hap) prepares eight files. For Hapanta 1 these are the four [platform installers](../installer/README.md#choose-a-download), `Hapanta-Specification.pdf`, `Hapanta-Specification.md`, `hapanta-1-source.zip` and `SHA256SUMS`. The source archive comes from `git archive` at the tagged commit and contains a single `hapanta-1/` root. The manifest covers those seven downloads. GitHub's automatic source archives are separate. See [download verification](../installer/README.md#verify-the-download).

The [artifact checks](domain/artifacts.hap) validate the Windows [PE signature and x64 machine type](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format#file-headers). On Linux and macOS the [bootstrap](../installer/bootstrap.sh) records the first 20 bytes of the bundled compiler to identify the architecture. The releaser checks the same bytes used for the digest without running any downloaded installer.

## Recover an interrupted promotion

If the promotion commit already exists, stay on that branch, keep the benchmark build directory and run

```powershell
hapanta @release --resume
```

A retry validates the existing commit and measured compiler, regenerates the specification, finds the pull request including a completed merge, and rechecks CI. Use the same fonts on retry. An interrupted upload can continue only for the same draft, target and matching files. The tool leaves unexpected assets, tags and published releases alone.

Resolve failed checks or missing reviews before retrying. If the branch needs code changes, commit the fixes first and run a fresh promotion. If the process stopped before the benchmark commit, inspect `git status` and set aside any partial generated changes before starting over.

## Test without publishing

The [entry point](main.hap) uses a [command parser](command.hap) built with `std.app.cli`. It accepts a single mode. The [workflow](workflow.hap) sequences the steps. [Domain rules](domain/package.hap) decide which release, commits, checks and assets qualify. The [local package](local/package.hap) handles files and processes, the [GitHub package](github/package.hap) reads checks and manages the pull request, and the [release package](release/package.hap) runs the benchmark and publisher and uploads the verified files.

```powershell
hapanta run tools/releaser -- --help
hapanta check tools/releaser
hapanta check tools/releaser/workspace.hap
hapanta build tools/releaser/workspace.hap --target check-policy
hapanta build tools/releaser/workspace.hap --target check-github
hapanta test tools/releaser/workspace.hap --profile release --jobs 2
hapanta test tools/releaser/workspace.hap --profile dev --jobs 2
hapanta run tools/releaser -- --version
```

The [Hapanta tests](tests.hap) cover release numbering, draft recovery, pull requests, CI, installer identity and the final asset manifest. They run offline without any launch grants. See also the [native installation checks](../installer/README.md#build-and-test).
