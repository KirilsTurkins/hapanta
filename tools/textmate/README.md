# Hapanta syntax highlighting

[All tools](../README.md) · [TextMate grammar](syntaxes/hapanta.tmLanguage.json) · [Language server](../lsp/README.md)

The grammar highlights `.hap` files, including `package.hap` and `workspace.hap`, and the generated `workspace.lock`. It works offline without starting Hapanta. The editor language ID is `hapanta` and the TextMate scope is `source.hapanta`.

## Use it in an editor

Run the commands below from the repository root. `node tools/textmate/bundle.js --version` reads [VERSION.txt](../../VERSION.txt) without writing files. For Hapanta 1 the native bundle records `1` and the generated VS Code manifest uses `1.0.0`.

- **IntelliJ IDEA** — Open **Settings → Editor → TextMate Bundles**, click **+** and select the [`tools/textmate`](.) directory that contains `package.json`. [JetBrains documents the supported bundle formats](https://www.jetbrains.com/help/idea/textmate.html).
- **TextMate on macOS** — Run `node tools/textmate/bundle.js`, then open `build/textmate/Hapanta.tmbundle`. The bundle includes both grammars, comment and bracket preferences, and the project notices.
- **Other TextMate clients** — Load [the JSON grammar](syntaxes/hapanta.tmLanguage.json) or use `Syntaxes/Hapanta.tmLanguage` inside the generated bundle for clients that read XML property lists.

### Visual Studio Code

Build a local [VSIX package](https://code.visualstudio.com/api/working-with-extensions/publishing-extension#packaging-extensions) with Node.js 22 or newer and npm.

```sh
node tools/textmate/bundle.js
cd build/textmate/vscode
npx @vscode/vsce@4.1.1 package --no-dependencies --out ../Hapanta.vsix
```

Choose **Extensions → … → Install from VSIX…** and select `build/textmate/Hapanta.vsix`. Open a `.hap` file and check that the status bar says **Hapanta**. Use **Developer: Inspect Editor Tokens and Scopes** to see how the current theme styles a token.

## What to look for

```hapanta
⍝ Sum across the columns of each row.
Totals ℤ[row:m,col:n] ⊨ ℤ[row:m]
Totals table∷ℤ[row:m,col:n] ⇐ +/@col table

"Each row keeps its label" ⊨
    grid ← [1‿2 ⋄ 3‿4]@[row,col]
    (Totals grid) ≡ (3‿7)@[row]
```

The first `⊨` declares a result law. The quoted heading introduces a test. In the definition, `Totals` is a verb, `table` is a parameter and `ℤ` is a built-in form. The fold names `col` as its axis. In `std.ui.Run`, the root and module have namespace scopes and `Run` has the standard function scope.

The grammar follows the [scanner](../../compiler/syntax/source.cpp), [name ranges](../../common/names.hpp), [lexical rules](../../docs/specification/02-lexical-structure.md) and [syntax](../../docs/specification/03-grammar.md). TextMate works one line at a time. A heading split across lines can receive ordinary expression colors, and an imported value can look like a chain of record fields. The [language server](../lsp/README.md) adds resolved names, diagnostics and navigation.

The [Markdown injection](syntaxes/hapanta-markdown.tmLanguage.json) recognizes backtick and tilde fences labeled `hapanta` or `hap`, including examples such as `hapanta reject` and `hapanta file workspace.hap`. A closing fence ends highlighting even when the example has an unclosed group.

## Test the grammar

Edit the JSON grammars in `syntaxes/`. Both editor packages use those files. Only the tests need the two development dependencies.

```sh
npm --prefix tools/textmate ci --ignore-scripts
npm --prefix tools/textmate test
npm --prefix tools/textmate run test:corpus
```

The tests run [VS Code’s TextMate engine](https://github.com/microsoft/vscode-textmate) with Oniguruma, check token spans and compare the native export to the JSON. The corpus test reads the checkout’s Hapanta files, checks for invalid tokens and ensures that each file finishes outside any open construct. With a local compiler, run `npm --prefix tools/textmate test -- --compiler hapanta` to check every built-in form and glyph example from `hapanta inspect --language`.
