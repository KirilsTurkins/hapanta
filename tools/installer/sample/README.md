# Package Field Notes

[Installer](../README.md) · [Workspace builds](../../../docs/guides/builds.md)

Field Notes installs a console app and an optional [quick start guide](docs/guide.txt). The [package manifest](package.hap) selects [main.hap](main.hap) as the entry point and exposes [resources/installer.json](resources/installer.json) as `installer`.

Build and run the [workspace](workspace.hap) from this directory.

```sh
hapanta build --list
hapanta build --target package --plan
hapanta build --target package
hapanta inspect-release .hapanta/build/main-1.0.hir
hapanta run .hapanta/build/main-1.0.hir --allow-unsigned --grant stdout
```

The task runs the [test](tests.hap) first. CI also runs `hapanta test workspace.hap --profile dev` to check the unoptimized program.

The unsigned development release needs only standard output and prints `Welcome to Field Notes.` The installer can then package the release together with the guide. Unchecking the guide leaves the program installed. The HIR filename follows the entry module and version. Keep its `source` relative to the directory containing `package.hap`.

## Build an installer directly

From the checkout root, use the compiler you built for this host. Adjust `from` to its directory. Select `ui` or `tui` in the [installer workspace](../workspace.hap). Both targets run the [Hapanta packager](../main.hap) with the same four inputs after `--`. Supply the product directory, compiler directory, new output path and absolute checkout root in that order. Use checkout-relative paths for the product, compiler directory and output. The packager creates missing parent directories and refuses to replace an existing file.

### Linux and macOS

This builds a terminal installer. The named process grant lets the packager invoke just the compiler and `tar`.

```sh
from=build/local
compiler="$PWD/$from/hapanta"
"$compiler" build tools/installer/sample/workspace.hap --target package
"$compiler" build tools/installer/workspace.hap --target tui --allow-run \
  --grant "files=manage:$PWD" --grant deploy \
  --grant env=HOME,PATH,TMPDIR,SDKROOT,DEVELOPER_DIR \
  --grant "spawn=set|compiler|$compiler|$PWD|tar|$(command -v tar)|$PWD" \
  -- tools/installer/sample "$from" build/installers/notes.run "$PWD"
chmod u+x build/installers/notes.run
```

Run `./build/installers/notes.run` and choose an unused directory.

### Windows

Use PowerShell to build a desktop installer. The process grant allows the packager to launch the compiler for inspection, packing and bundling.

```powershell
$from = 'build/local/Release'
$root = $PWD.Path.Replace('\', '/')
$compiler = "$root/$from/hapanta.exe"
$vars = 'PATH,USERPROFILE,SystemRoot,ProgramFiles,ProgramData,LOCALAPPDATA,APPDATA,TEMP,TMP,COMSPEC,PATHEXT'
$grants = @('--grant', "files=manage:$root", '--grant', 'deploy', '--grant', "env=$vars", '--grant', "spawn=set|compiler|$compiler|$root")
& $compiler build tools/installer/sample/workspace.hap --target package
& $compiler build tools/installer/workspace.hap --target ui --allow-run @grants `
  -- tools/installer/sample $from build/installers/notes.exe $root
```

Open `build/installers/notes.exe`. For the terminal interface, use `--target tui` and choose a different output name. See the [installer guide](../README.md#build-your-first-installer) for signing options and release checks.
