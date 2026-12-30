# Hapanta Installer

[All tools](../README.md) · [Field Notes example](sample/README.md) · [Install Hapanta](#install-hapanta) · [Release checks](#build-and-test)

Package a desktop app, a command-line tool, or a suite of programs into one offline installer. Mix portable HIR releases with native binaries, shared libraries and data. A single product description controls both interfaces.

| Workspace target | Experience |
| --- | --- |
| `ui` | Native window with a destination field, component checkboxes, a PATH switch and an Install button |
| `tui` | Keyboard and mouse controls in a full-screen terminal. Small screens and redirected streams use line prompts. Use `-yes` for automation in either profile. |

## Build your first installer

The [installer workspace](workspace.hap) defines two run targets. Choose `ui` or `tui` independently of the product. Preview either target from the checkout root.

```sh
hapanta build tools/installer/workspace.hap --target ui --plan
hapanta build tools/installer/workspace.hap --target tui --plan
```

[Build Field Notes directly with Hapanta](sample/README.md#build-an-installer-directly) to supply the product, host paths and permissions. The [sample workspace](sample/workspace.hap) owns the application’s tests and HIR release.

The [CMake wrapper](../../cmake/Installer.cmake) used by CI maps `-Dprofile` to the workspace target and supplies those grants for you. Run these commands from the Hapanta checkout, replacing `build/local/Release` with the directory containing the compiler. A single-configuration build usually uses `build/local`.

```sh
hapanta build tools/installer/sample/workspace.hap --target package
cmake -Dfrom=build/local/Release -Dproduct=tools/installer/sample -Dprofile=ui -P cmake/Installer.cmake
cmake -Dfrom=build/local/Release -Dproduct=tools/installer/sample -Dprofile=tui -P cmake/Installer.cmake
```

Open `build/installers/setup-ui.exe` or run `build/installers/setup-tui.exe` on Windows. The POSIX preview produces `.run` files. Choose a new destination for each installation. The Field Notes example always installs the program and lets you skip the guide.

## Package your own application

Place [resources/installer.json](sample/resources/installer.json) in your project and point `-Dproduct` at the project directory. For a Hapanta app, declare the `installer` resource in [package.hap](sample/package.hap).

```hapanta
⟨
    name: "example/studio",
    resources: ⟨installer: "resources/installer.json"⟩,
    entry: "main.Main"
⟩
```

The builder follows the declared path. For a native app without `package.hap`, put your release files and `resources/installer.json` in a directory such as `build/my-app` and use `-Dproduct=build/my-app`. Choose a fresh output with `-Doutput=build/installers/my-app.exe`.

This example bundles a Hapanta app, an optional native utility and an assets directory.

```json
{
  "id": "studio",
  "name": "Studio",
  "version": "2.1",
  "folder": "Studio/2.1",
  "addPath": false,
  "options": [
    {"id": "export", "label": "Export utility", "selected": true}
  ],
  "inputs": [
    {"kind": "hir", "source": "studio.hir", "target": "studio", "option": "", "grants": ["window"]},
    {"kind": "program", "source": "export.exe", "target": "export.exe", "option": "export"},
    {"kind": "tree", "source": "assets", "target": "assets", "option": ""}
  ],
  "actions": []
}
```

Use a lowercase application ID and unique option IDs. The words `default` and `none` are reserved. `folder` is relative to the user's programs directory. `addPath` sets the default for the PATH prompt. Use empty arrays for products without options or actions. An empty `option` means required. Give related inputs and actions the same option ID to switch them together.

| Input kind | What gets installed |
| --- | --- |
| `hir` | One program per release. Supply the target without an extension. Windows builds a launcher bundle for each program and honors its own release permissions. POSIX compiles the HIR locally using its `grants` and keeps the HIR beside the program. |
| `program` | A native executable for this host. Specify the actual target filename, including any extension. |
| `file` | One library, configuration file, license or data file. |
| `tree` | Files below a directory, preserving relative paths. List native POSIX executables separately as programs to set the executable bit. |
| `sources` | A tree restricted to Hapanta source files. |

Use slash-separated relative paths. Each source is relative to the product directory and each target is relative to the installation directory. Avoid links and overlapping destinations. The HIR resource budget is 128 MiB for all packaged data, including the index and embedded programs.

### Run a setup action

Actions run in order after extraction and before publication. For example, include a root-level `program` named `export.exe` and add this object to `actions`.

```json
{"option": "export", "program": "export.exe", "args": ["--version"], "expect": "Export 2."}
```

The program receives literal arguments in the staging directory. A whole argument equal to `{stage}` expands to that directory. Setup checks for exit code zero and a stdout prefix matching `expect`. Use `""` to check only the exit code. Keep actions inside the stage. Discarding a failed installation cannot undo external side effects. An optional PATH change happens after publication.

### Distribution and trust

The builder uses `hapanta pack` and, on Windows, `hapanta bundle`. First launch verifies the setup release and compiles it locally. No preinstalled Hapanta compiler is needed. Development bundles prompt before running. For Windows distribution, pass `-Dcertificate=FINGERPRINT` with a signing identity as described in the [publishing guide](../../docs/implementation/distribution.md). The builder scans Windows programs and the finished installer through AMSI.

Linux and macOS use a [small shell bootstrap](bootstrap.sh) with the matching compiler, runtime and installer HIR in an offline archive. They still require the native linker toolchain. Build separately on each target host. Setup requests the powerful `deploy` grant, which allows installing files, running staged programs and changing the user PATH. Only run installers from trusted publishers.

## Install Hapanta

Each installer contains the native compiler, runtime, readable standard library, notices, project starters and account tools. Setup runs as your user, works offline and asks before changing your PATH.

The installation includes the combined terms in `standard/NOTICE.txt`, with individual licenses in `standard/LICENSES/` and beside the data they cover. See [what to redistribute](../../docs/licensing.md#what-to-redistribute) when shipping an application.

### Choose a download

Choose an installer and `SHA256SUMS` from the same [Hapanta release](https://github.com/KirilsTurkins/hapanta/releases). If the repository is private, sign in with an account that has access. The examples use Hapanta 1. Substitute your release number and platform throughout.

| Host | Installer | Requirements |
| --- | --- | --- |
| Windows x64 | `hapanta-1-windows-x64-setup.exe` | Native x64 Windows. The installer includes the linker support, application launcher and finalizer. |
| [Linux x86-64](../../docs/implementation/linux.md) | `hapanta-1-linux-x64-setup.run` | Developer preview built on Ubuntu 24.04. Install G++ 13 or later, the development libraries and binutils with `/usr/bin/c++` available. |
| [macOS Intel](../../docs/implementation/macos.md) | `hapanta-1-macos-x64-setup.run` | Developer preview. Use Xcode 26 or newer and the selected Apple command line tools. |
| [macOS Apple Silicon](../../docs/implementation/macos.md) | `hapanta-1-macos-arm64-setup.run` | Developer preview. Use Xcode 26 or newer and a native ARM terminal. |

### Verify the download

Hapanta installers are unsigned. The release tag, downloads and `SHA256SUMS` can change after publication. A matching checksum detects a corrupted download. To check the origin as well, compare against a digest you trust independently of the download page.

In the download directory, compare the full SHA-256 digest with the line for the exact filename in `SHA256SUMS`. Stop if the filename is missing or the digests differ. For a [private rehearsal](../releaser/README.md#publish-a-mutable-test-in-a-private-repository), compare the manifest with the original on the release host.

On Windows, run these commands in PowerShell. Letter case in the digest does not matter.

```powershell
(Get-FileHash -LiteralPath .\hapanta-1-windows-x64-setup.exe -Algorithm SHA256).Hash
Select-String -LiteralPath .\SHA256SUMS -SimpleMatch '  hapanta-1-windows-x64-setup.exe'
```

On Linux use `sha256sum hapanta-1-linux-x64-setup.run`. On macOS use `shasum -a 256 hapanta-1-macos-arm64-setup.run` or the Intel filename.

### Run setup

Windows shows its launcher trust and permission prompt before first use. Run the downloaded installer with `--version` to print its release number and exit before setup. On Windows, open the executable or run it in PowerShell to install.

```powershell
.\hapanta-1-windows-x64-setup.exe
```

On Linux or macOS make the downloaded file executable and run it. Use the filename for your processor.

```sh
chmod +x hapanta-1-linux-x64-setup.run
./hapanta-1-linux-x64-setup.run
```

Use Tab to move, Space to toggle options and Enter on Install or Cancel. In line mode press Enter to keep a default. All four tools start selected. You can answer `n` to any of them.

| Choice | Command | Purpose |
| --- | --- | --- |
| `lsp` | `hapanta lsp` | [Language server](../lsp/README.md) for editor features |
| `dap` | `hapanta dap` | [Debug adapter](../dap/README.md) for breakpoints and stepping |
| `fmt` | `hapanta fmt .` | [Formatter](../formatter/README.md) |
| `lint` | `hapanta lint .` | [Linter](../linter/README.md) |

Hapanta programs are [specific to their machine](../../docs/implementation/host.md). Setup provisions the Windows compiler locally and compiles the chosen tools from their bundled Hapanta sources on each platform. Keep the installation directory together. Run setup again on a different machine.

Open a new terminal and check the installation.

```sh
hapanta --version
hapanta new --list
```

### Install without prompts

Use `-yes` with the choices you want. Run the installer with `-help` for all options.

```powershell
.\hapanta-1-windows-x64-setup.exe --hapanta run --quiet --allow-unsigned --grant argv --grant deploy --grant stdin --grant stdout --grant terminal -- -yes "-tools=lsp,dap" -dir "$HOME\Apps\Hapanta\1"
```

```sh
./hapanta-1-linux-x64-setup.run -yes -tools=none -path=false -dir "$HOME/apps/hapanta/1"
```

### Upgrade or remove Hapanta

The default destination is `%LOCALAPPDATA%\Programs\Hapanta\1` on Windows and `~/.local/share/hapanta/1` on Linux and macOS. The installer prepares the files in a temporary directory beside the destination and refuses to overwrite an existing directory. On Windows it retries the final rename for up to about 2.5 seconds if another process briefly holds a file open. To upgrade or change components, install into a fresh directory. Keep the previous directory until you have checked the new compiler and tested your project.

With PATH selected, Windows updates only the current user's PATH. Bash uses `~/.bashrc` on Linux and `~/.bash_profile` on macOS. Zsh uses `.zshrc` under `ZDOTDIR` or your home directory. A POSIX login shell uses `~/.profile`. For another shell, choose `-path=false` and add the destination to your shell configuration.

Open a new terminal. Use `Get-Command hapanta -All` on Windows or `command -v hapanta` on Linux and macOS to see which installation runs. Confirm the result with `hapanta --version`. To switch back, run the earlier compiler by its full path or put its directory first on PATH. Update any editor configured with an absolute compiler path.

To uninstall, remove the installation directory after closing the tools. Remove that directory from your user PATH on Windows or delete the corresponding `# Hapanta` block from your shell profile.

## Build and test

The [builder](main.hap) reads a product directory or the [Hapanta kit definition](kit.hap). Run `hapanta build tools/installer/workspace.hap --target build-packager` to compile the packager without generating an installer. The [shared installation code](core/install.hap) runs behind the [terminal](tui/main.hap) and [desktop](ui/main.hap) entry points.

```sh
hapanta test tools/installer/workspace.hap --jobs 2
hapanta build tools/installer/workspace.hap --target test-installation --jobs 2
hapanta build tools/installer/workspace.hap --target test-interfaces --jobs 2
cmake -Dfrom=build/local/Release -Dproduct=hapanta -Dprofile=tui -Dverify=ON -P cmake/Installer.cmake
```

The [release checks](tests/verify.hap) install the default kit and the compiler-only kit in separate temporary directories with PATH changes disabled. The default installation must reject an occupied destination, preserve licenses, run a small program and pass the starter, formatter, linter, LSP and DAP checks. The compiler-only installation must retain the built-in project commands and omit the optional tools and their sources. See [publishing Hapanta](../releaser/README.md) for all four release jobs.
