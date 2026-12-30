# Hapanta Windows launcher

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Ship one Windows x64 executable. On first launch it checks the bundled release and builds a native application for the destination machine. Later launches reuse the cached build.

## Quick start

Start with a trusted development `.hir` file from the [release walkthrough](../../docs/implementation/distribution.md#try-a-development-release). From its directory, bundle the release and inspect the resulting executable.

```powershell
hapanta bundle Welcome.hir -o Welcome.exe --allow-unsigned
.\Welcome.exe --hapanta inspect --quiet --allow-unsigned
```

The second command prints a JSON report. Use `--allow-unsigned` only for trusted development builds. Follow the [signing instructions](../../docs/implementation/launcher.md#trust-and-publishing) for a signed release.

## Usage

### Choose a deployment mode

| Mode | How it runs |
| --- | --- |
| Desktop (default) | Open the bundled executable. The launcher checks the cached build, compiles on a miss and starts the application. |
| Managed | Bundle with `--deployment managed`. Run `App.exe --hapanta prepare` during deployment and start the native executable at the returned path. |

The bundle includes the launcher, release, finalizer and native support. Keep the matching toolchain together when publishing. Distribute the resulting application executable to users.

### Pass arguments

Use `App.exe --hapanta --version` to read the launcher’s Hapanta release from standard output without installing or starting the application. A desktop launch forwards ordinary arguments, including `--version`, to the application. Use `App.exe --hapanta run --` before application arguments that begin with a literal `--hapanta`. See the [command parser](options_windows.go) and [launcher guide](../../docs/implementation/launcher.md) for management commands and approval settings.

## Build and test

The [CMake target](../../cmake/Launcher.cmake) builds the Go launcher template as part of the compiler build. For direct Go commands, [select the launcher workspace](../../docs/implementation/testing.md#go-tools-and-tests) to run the launcher and compiler checks together. The launcher tests cover the bundle format, compiler worker, desktop lifecycle and installed programs.

```sh
cmake --build --preset verify --target hapanta hir_tests
ctest --preset verify -R "^launcher[.]"
```

[Startup](main_windows.go) handles the request and [launch selection](launch_windows.go) checks the cached executable.
