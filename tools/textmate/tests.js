// Run the actual TextMate/Oniguruma scanner, including state between lines.
const assert = require('node:assert/strict')
const { execFileSync } = require('node:child_process')
const fs = require('node:fs')
const path = require('node:path')
const tm = require('vscode-textmate')
const onig = require('vscode-oniguruma')
const { bundle, extension } = require('./bundle')
const { languages: [language], grammars: [syntax, fences] } = require('./package.json').contributes
const config = require(language.configuration)
const source = require(syntax.path)
const root = path.resolve(__dirname, '../..')

function configuration() {
    assert.equal(language.id, 'hapanta')
    assert.equal(syntax.language, language.id)
    assert.equal(syntax.scopeName, 'source.hapanta')
    assert.equal(source.scopeName, syntax.scopeName)
    assert.deepEqual(language.extensions, ['.hap'])
    assert.deepEqual(language.filenames, ['workspace.lock'])
    assert.deepEqual(source.fileTypes, ['hap', 'workspace.lock'])
    assert.deepEqual(fences.injectTo, ['text.html.markdown'])
    assert.equal(fences.embeddedLanguages['meta.embedded.block.hapanta'], language.id)
    assert.equal(config.comments.lineComment, '⍝')
    assert.equal(config.brackets.map(pair => pair.join('')).join(''), '()[]{}⟨⟩⟦⟧')
    const words = new RegExp(config.wordPattern, 'g')
    assert.deepEqual('∆面積2←¯0.25e¯3f32×α𠀀_ℚ'.match(words),
        ['∆面積2', '←', '¯0.25e¯3f32', '×', 'α𠀀', '_', 'ℚ'])
    const indent = new RegExp(config.indentationRules.increaseIndentPattern)
    for (const line of ['F x ⇐', '"Check ⍝" ⊨ ⍝ comment', '    value ← ⟨']) assert.match(line, indent)
    for (const line of ['⍝ F x ←', 'x ← "⍝ [ ⇐"', '    _ ← 1 ⍝ [']) assert.doesNotMatch(line, indent)
    assert.match('    ⟧', new RegExp(config.indentationRules.decreaseIndentPattern))

    const files = bundle()
    const version = fs.readFileSync(path.join(root, 'VERSION.txt'), 'utf8').trim()
    const manifest = require('./package.json')
    const lock = require('./package-lock.json')
    assert.equal(lock.version, manifest.version)
    assert.equal(lock.packages[''].version, manifest.version)
    assert.equal(tm.parseRawGrammar(files['info.plist']).version, version)
    assert.equal(execFileSync(process.execPath, [require.resolve('./bundle'), '--version'],
        { encoding: 'utf8' }).trim(), 'Hapanta ' + version)
    const { uuid, ...native } = tm.parseRawGrammar(files['Syntaxes/Hapanta.tmLanguage'])
    assert.ok(uuid)
    assert.deepEqual(native, source, 'Native TextMate bundle must match the JSON grammar')
    const { uuid: injectionID, ...markdown } = tm.parseRawGrammar(files['Syntaxes/Hapanta Markdown.tmLanguage'])
    assert.ok(injectionID && injectionID !== uuid)
    assert.deepEqual(markdown, require(fences.path))
    const preferences = tm.parseRawGrammar(files['Preferences/Hapanta.tmPreferences'])
    assert.equal(preferences.scope, source.scopeName)
    assert.deepEqual(preferences.settings.highlightPairs, config.brackets)

    const staged = extension()
    assert.deepEqual(JSON.parse(staged[syntax.path]), source)
    assert.deepEqual(JSON.parse(staged[fences.path]), markdown)
    const editor = JSON.parse(staged['package.json'])
    assert.equal(editor.version, version + '.0.0')
    assert.deepEqual(editor.contributes, manifest.contributes)
    assert.ok(!editor.scripts && !editor.devDependencies && !editor.main)
    for (const name of ['LICENSE', 'NOTICE.txt']) assert.ok(files[name] && files[name] === staged[name])
}

async function registry() {
    await onig.loadWASM(fs.readFileSync(require.resolve('vscode-oniguruma/release/onig.wasm')))
    return new tm.Registry({
        onigLib: Promise.resolve({
            createOnigScanner: patterns => new onig.OnigScanner(patterns),
            createOnigString: text => new onig.OnigString(text)
        }),
        getInjections: scope => fences.injectTo.includes(scope) ? [fences.scopeName] : [],
        loadGrammar: async scope => {
            // A minimal Markdown host lets us test injection ordering without shipping another grammar.
            if (scope === 'text.html.markdown') return {
                scopeName: scope,
                patterns: [{ name: 'markup.fenced_code.block.markdown', begin: '^~~~', end: '^~~~' }]
            }
            const entry = [syntax, fences].find(item => item.scopeName === scope)
            assert.ok(entry, scope)
            const raw = fs.readFileSync(path.join(__dirname, entry.path), 'utf8')
            const grammar = tm.parseRawGrammar(raw, entry.path)
            assert.equal(grammar.scopeName, scope)
            return grammar
        }
    })
}

function scan(grammar, text, file, visit) {
    let state = tm.INITIAL
    let offset = 0
    const lines = text.split(/\r\n?|\n/)
    for (const [index, line] of lines.entries()) {
        const { ruleStack, stoppedEarly, tokens } = grammar.tokenizeLine(line, state, 2000)
        if (stoppedEarly) assert.fail(file + ':' + (index + 1) + ' exceeded the line budget')
        state = ruleStack
        for (const token of tokens) {
            if (visit) visit(token, offset)
            else if (token.scopes.some(scope => scope.startsWith('invalid.'))) {
                assert.fail(file + ':' + (index + 1) + ' invalid token ' +
                    JSON.stringify(line.slice(token.startIndex, token.endIndex)))
            }
        }
        offset += line.length + 1
    }
    assert.equal(state.depth, 1, file + ' left a rule open at EOF')
    return lines.length
}

function examples(grammar) {
    // Each expected spelling must have the given scope across its entire UTF-16 span.
    let checks = 0
    function check(text, ...expected) {
        const scopes = []
        const allowed = new Set(expected.map(([, scope]) => scope + '.hapanta'))
        scan(grammar, text, text.slice(0, 60), (token, offset) => {
            const invalid = token.scopes.find(scope => scope.startsWith('invalid.'))
            if (invalid && !allowed.has(invalid)) assert.fail(invalid + ' in ' + text.slice(0, 120))
            for (let i = token.startIndex; i < token.endIndex; i++) scopes[offset + i] = token.scopes
        })
        let from = 0
        for (const [word, scope] of expected) {
            const start = text.indexOf(word, from)
            assert.ok(start >= 0, 'Missing ' + word + ' in ' + text)
            from = start + word.length
            for (let i = start; i < from; i++) {
                assert.ok(scopes[i].includes(scope + '.hapanta'),
                    JSON.stringify(word) + ' expected ' + scope + ', got ' + scopes[i] + ' in ' + text.slice(0, 120))
            }
            checks++
        }
    }

    check('⎕ env Read rows∷u8[row:m,col:n] ⇐ ⎕ env here.files.Load rows',
        ['⎕', 'storage.modifier.request'], ['env', 'variable.parameter'], ['Read', 'entity.name.function'],
        ['rows', 'variable.parameter'], ['∷', 'keyword.operator.type'], ['u8', 'storage.type'],
        ['row', 'entity.name.label.axis'], [':', 'punctuation.separator.axis'], ['m', 'variable.other.dimension'],
        ['⇐', 'keyword.operator.assignment.shared'], ['⎕', 'keyword.control.request'],
        ['env', 'variable.other.readwrite'], ['here', 'entity.name.namespace.local'],
        ['files', 'entity.name.namespace'], ['Load', 'variable.function'])
    check('▦ left∷f32 Blend right∷paint.colors.pixel ← ▦(left × right)',
        ['▦', 'storage.modifier.gpu'], ['left', 'variable.parameter'], ['f32', 'storage.type'],
        ['Blend', 'entity.name.function'], ['right', 'variable.parameter'],
        ['paint', 'entity.name.namespace'], ['colors', 'entity.name.namespace'], ['pixel', 'entity.name.type'],
        ['←', 'keyword.operator.assignment.local'], ['▦', 'keyword.control.gpu'])
    check('⟨f: Callback, item: ⟨name: who⟩⟩ Handle …rest ← Callback rest',
        ['f', 'variable.other.property'], ['Callback', 'variable.parameter.function'],
        ['name', 'variable.other.property'], ['who', 'variable.parameter'], ['Handle', 'entity.name.function'],
        ['…', 'keyword.operator.rest'], ['rest', 'variable.parameter'], ['Callback', 'variable.function'])
    check('    ⟨ok: ⟨data: bytes, rest: _⟩⟩ ↞ reply',
        ['ok', 'variable.other.property'], ['bytes', 'variable.parameter'],
        ['_', 'variable.language.discard'], ['↞', 'keyword.control.continuation'])
    check('Make ∷target ← target', ['Make', 'entity.name.function'], ['target', 'variable.parameter.type'])
    check('Alias ← std.ui.Run', ['Alias', 'entity.name.function'], ['std', 'entity.name.namespace.standard'],
        ['ui', 'entity.name.namespace'], ['.', 'punctuation.accessor.dot'], ['Run', 'support.function'])
    check('value ← std.http.cookie.Parse arg', ['value', 'variable.other.definition'],
        ['http', 'entity.name.namespace'], ['cookie', 'entity.name.namespace'], ['Parse', 'support.function'])
    check('x ← geo.measure.Area row.text', ['geo', 'entity.name.namespace'], ['Area', 'variable.function'],
        ['row', 'variable.other.readwrite'], ['text', 'variable.other.property'])
    check('x ← std.math.pi', ['pi', 'support.constant'])
    check('Sum ℤ[row:m] ⊨ ℤ', ['Sum', 'entity.name.function.law'], ['⊨', 'keyword.control.law'])
    check('days ← ℤ[row,col:n]\nbase ← values[row]', ['row', 'entity.name.label.axis'],
        ['col', 'entity.name.label.axis'], ['n', 'variable.other.dimension'], ['row', 'variable.other.readwrite'])
    check('Read cells∷pixel[day:\n    length] ⇐ cells',
        ['pixel', 'entity.name.type'], ['day', 'entity.name.label.axis'], ['length', 'variable.other.dimension'],
        [']', 'punctuation.section.brackets.end'], ['⇐', 'keyword.operator.assignment.shared'])
    check('"Here ⍝ ""⇐"" ↞" ⊨ true', ['⍝', 'string.quoted.double'], ['""', 'constant.character.escape.quote'],
        ['⊨', 'keyword.control.test'], ['true', 'constant.language.boolean'])
    check('0 = n : ↯ "bad"', ['=', 'keyword.operator.comparison'], [':', 'keyword.control.guard'],
        ['↯', 'keyword.control.raise'])

    check('¯0xAf32 7r11 ¯128i8 255u8 3f32 1.0e¯2f64 42 1e¯1 - 4',
        ['¯0xAf32', 'constant.numeric.integer.hexadecimal'], ['7r11', 'constant.numeric.rational'],
        ['¯128i8', 'constant.numeric.integer'], ['255', 'constant.numeric.integer'], ['u8', 'storage.type.numeric'],
        ['3f32', 'constant.numeric.float'], ['1.0e¯2f64', 'constant.numeric.float'],
        ['42', 'constant.numeric.integer'], ['1e¯1', 'constant.numeric.decimal'], ['-', 'keyword.operator.arithmetic'])
    check('∆面積 α𠀀2 ← α𠀀2×Δια ÷ Яркость Àrea ℤ2 falsehood u8x text',
        ['∆面積', 'entity.name.function'], ['α𠀀2', 'variable.parameter'], ['α𠀀2', 'variable.other.readwrite'],
        ['×', 'keyword.operator.arithmetic'], ['Δια', 'variable.function'], ['÷', 'keyword.operator.arithmetic'],
        ['Яркость', 'variable.function'], ['Àrea', 'variable.function'], ['ℤ2', 'variable.other.readwrite'],
        ['falsehood', 'variable.other.readwrite'], ['u8x', 'variable.other.readwrite'], ['text', 'storage.type'])
    check('b"β\\n" b "⍝" ab"X" \'🌐\' \'\\t\' ' + "''''", ['b', 'storage.type.bytes'],
        ['β', 'string.quoted.double.bytes'], ['\\n', 'constant.character.escape'],
        ['b', 'variable.other.readwrite'], ['⍝', 'string.quoted.double'], ['ab', 'variable.other.readwrite'],
        ['X', 'string.quoted.double'], ['🌐', 'string.quoted.single'], ['\\t', 'constant.character.escape'],
        ["'", 'punctuation.definition.string.end'], ["'", 'punctuation.definition.string.begin'],
        ["''", 'constant.character.escape.quote'])
    check('truth ← true2‿false_42', ['true2', 'variable.other.readwrite'],
        ['false', 'constant.language.boolean'], ['_', 'variable.language.focus'], ['42', 'constant.numeric.integer'])
    check('byte ← b""\ntextual ← "x\\r\\t"', ['byte', 'variable.other.definition'], ['b', 'storage.type.bytes'],
        ['""', 'string.quoted.double.bytes'], ['\\r', 'constant.character.escape'], ['\\t', 'constant.character.escape'])
    check('x ← "a\\\\b\\"c" ⍝ TODO: ⇐ false ]', ['\\\\', 'constant.character.escape'],
        ['\\"', 'constant.character.escape'], ['⍝', 'punctuation.definition.comment'],
        ['TODO', 'keyword.other.annotation'], ['⇐ false ]', 'comment.line'])
    check('⟨name: (first , last),\n data: [1‿2 ⋄ ⍝ ]\n        3‿4]@[row,col]⟩',
        ['name', 'variable.other.property'], [':', 'punctuation.separator.key-value'],
        [',', 'keyword.operator.array'], [',', 'punctuation.separator.field'],
        ['‿', 'punctuation.separator.strand'], ['⋄', 'punctuation.separator.item'],
        [']', 'comment.line'], ['3', 'meta.brackets'], ['@', 'keyword.operator.axis'],
        ['row', 'entity.name.label.axis'], [',', 'punctuation.separator.axis'], ['⟩', 'punctuation.section.record.end'])
    check('⟦+/₂@row ⋄ F.G ⋄ {⍺ ∖ ⍵}¨⟧ x[day:0…2]', ['⟦', 'meta.function.fork'],
        ['/₂', 'keyword.operator.fold'], ['row', 'entity.name.label.axis'], ['.', 'keyword.operator.product'],
        ['{', 'meta.function.anonymous'], ['⍺', 'variable.language.argument'], ['∖', 'keyword.operator.search'],
        ['⍵', 'variable.language.argument'], ['¨', 'keyword.operator.cells'],
        ['day', 'entity.name.label.axis'], ['…', 'keyword.operator.slice'])
    check('_ ← +\\@day a ⌾ _.cost', ['_', 'variable.language.discard'], ['\\', 'keyword.operator.scan'],
        ['day', 'entity.name.label.axis'], ['⌾', 'keyword.operator.composition'],
        ['_', 'variable.language.focus'], ['cost', 'variable.other.property'])
    check('labels @ [1 ⋄ 2]', ['@', 'keyword.operator.axis'], ['[', 'meta.brackets'])
    check('[first , last] v[, ids] a[i,j] +.Times b', [',', 'keyword.operator.array'],
        [',', 'keyword.operator.array'], [',', 'punctuation.separator.dimension'],
        ['.', 'keyword.operator.product'], ['Times', 'variable.function'])
    check('∑ items ⊩ ⟨extent: ·⟩ ⇝ flag', ['∑', 'keyword.operator.arithmetic'],
        ['⊩', 'keyword.operator.type'], ['·', 'constant.language.slot'], ['⇝', 'keyword.operator.type.function'])

    check('0x 1r 2e¯ 7i12 2.4u8 * \t ]', ['0x', 'invalid.illegal.number'], ['1r', 'invalid.illegal.number'],
        ['2e¯', 'invalid.illegal.number'], ['7i12', 'invalid.illegal.numeric-suffix'],
        ['2.4u8', 'invalid.illegal.numeric-suffix'], ['*', 'invalid.illegal.character'],
        ['\t', 'invalid.illegal.tab'], [']', 'invalid.illegal.unmatched'])
    check('"\\q" \'ab\'', ['\\q', 'invalid.illegal.escape'], ["'", 'invalid.illegal.character-width'])
    check('unfinished ← [⟨x: "unterminated\nNext x ⇐ x',
        ['"', 'invalid.illegal.unterminated-string'], ['unterminated', 'string.quoted.double'],
        ['Next', 'entity.name.function'], ['⇐', 'keyword.operator.assignment.shared'])
    check('7'.repeat(8000), ['7'.repeat(8000), 'constant.numeric.integer'])
    check('α'.repeat(8000) + '.field', ['α'.repeat(8000), 'variable.other.readwrite'], ['field', 'variable.other.property'])
    console.log(checks + ' scope checks passed')
}

function markdown(grammar) {
    const text = [
        'prose', '```hapanta reject', 'value ← [', '```', 'outside',
        '~~~hapanta file workspace.hap', '⟨members: []⟩', '~~~~',
        '~~~other', '```hapanta', 'unrelated', '```', '~~~', 'more prose'
    ].join('\n')
    const embedded = []
    scan(grammar, text, 'fenced examples', (token, offset) => {
        if (token.scopes.includes('source.hapanta')) {
            assert.ok(token.scopes.includes('meta.embedded.block.hapanta'))
            embedded.push(text.slice(offset + token.startIndex, offset + token.endIndex).trimEnd())
        }
    })
    assert.equal(embedded.join(''), 'value←[⟨members:[]⟩')
}

function languageCatalog(grammar, compiler) {
    const catalog = JSON.parse(execFileSync(compiler, ['inspect', '--language'], { encoding: 'utf8' }))
    for (const form of catalog.forms) {
        scan(grammar, form, form, token => assert.ok(token.scopes.includes('storage.type.hapanta'), form))
    }
    for (const glyph of catalog.glyphs) scan(grammar, glyph.example, glyph.spelling)
    console.log(catalog.forms.length + ' forms and ' + catalog.glyphs.length + ' compiler examples passed')
}

function corpus(grammar) {
    const paths = execFileSync('git', ['ls-files', '-z', '--cached', '--others', '--exclude-standard',
        '--', '*.hap', 'workspace.lock', '*/workspace.lock'], { cwd: root, encoding: 'utf8' })
    let files = 0
    let lines = 0
    for (const name of new Set(paths.split('\0'))) {
        const file = path.join(root, name)
        if (!name || !fs.existsSync(file)) continue
        lines += scan(grammar, fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, ''), name)
        files++
    }
    assert.ok(files > 0)
    console.log(files + ' files and ' + lines + ' lines passed')
}

async function main() {
    configuration()
    const engine = await registry()
    try {
        const grammar = await engine.loadGrammar(syntax.scopeName)
        examples(grammar)
        markdown(await engine.loadGrammar('text.html.markdown'))
        const args = process.argv.slice(2)
        if (args.includes('--compiler')) {
            const command = args[args.indexOf('--compiler') + 1]
            languageCatalog(grammar, command && !command.startsWith('--') ? command : 'hapanta')
        }
        if (args.includes('--corpus')) corpus(grammar)
    } finally {
        engine.dispose()
    }
}

main().catch(error => {
    console.error(error)
    process.exitCode = 1
})
