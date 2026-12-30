// The JSON grammar is the only source. Native TextMate reads XML property lists.
const fs = require('node:fs')
const path = require('node:path')
const manifest = require('./package.json')
const { languages: [language], grammars: [syntax, fences] } = manifest.contributes
const grammar = require(syntax.path)
const config = require(language.configuration)

const root = path.resolve(__dirname, '../..')
const destination = path.join(root, 'build/textmate')
const version = fs.readFileSync(path.join(root, 'VERSION.txt'), 'utf8').trim()
if (!/^[1-9][0-9]*$/.test(version)) throw new Error('Invalid VERSION.txt')

function escapeXML(text) {
    return text.replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('>', '&gt;')
}

// The grammar, metadata and preferences use only strings, arrays and dictionaries.
function value(item) {
    if (typeof item === 'string') return '<string>' + escapeXML(item) + '</string>'
    if (Array.isArray(item)) return '<array>\n' + item.map(value).join('\n') + '\n</array>'
    if (!item || typeof item !== 'object') throw new TypeError('Unsupported plist value ' + item)
    const entries = Object.entries(item).map(([key, child]) =>
        '<key>' + escapeXML(key) + '</key>\n' + value(child))
    return '<dict>\n' + entries.join('\n') + '\n</dict>'
}

function plist(item) {
    return [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">',
        '<plist version="1.0">',
        value(item),
        '</plist>',
        ''
    ].join('\n')
}

function notices() {
    return {
        'LICENSE': fs.readFileSync(path.join(root, 'LICENSE'), 'utf8'),
        'NOTICE.txt': fs.readFileSync(path.join(root, 'LICENSES/NOTICE.txt'), 'utf8')
    }
}

function bundle() {
    return {
        ...notices(),
        'info.plist': plist({
            uuid: 'EF43813B-7B5F-4A7A-8634-BD408AAEE1F3',
            name: grammar.name,
            version
        }),
        'Syntaxes/Hapanta.tmLanguage': plist({
            uuid: '663F9F70-C177-4B97-94D9-8624539CAAED',
            ...grammar
        }),
        'Syntaxes/Hapanta Markdown.tmLanguage': plist({
            uuid: '834DE7C7-4F6C-4C72-80DB-A18DC5C9D273',
            ...require(fences.path)
        }),
        'Preferences/Hapanta.tmPreferences': plist({
            uuid: 'C64EACD1-0182-4F61-BF67-ED7FCF6FC752',
            name: 'Hapanta editing',
            scope: grammar.scopeName,
            settings: {
                shellVariables: [{ name: 'TM_COMMENT_START', value: config.comments.lineComment + ' ' }],
                highlightPairs: config.brackets,
                smartTypingPairs: config.surroundingPairs,
                ...config.indentationRules
            }
        })
    }
}

// Stage only editor data. The scanner, development scripts and tests stay in the checkout.
function extension() {
    const { devDependencies, scripts, ...editor } = manifest
    // The distributed extension uses SemVer for the shared integer release.
    editor.version = version + '.0.0'
    const files = notices()
    for (const file of [language.configuration, syntax.path, fences.path]) {
        files[file] = fs.readFileSync(path.join(__dirname, file), 'utf8')
    }
    editor.files = Object.keys(files).map(name => name.replace(/^\.\//, ''))
    files['package.json'] = JSON.stringify(editor, null, 2) + '\n'
    return files
}

function write(directory, files) {
    const folder = path.join(destination, directory)
    for (const [file, contents] of Object.entries(files)) {
        const target = path.join(folder, file)
        fs.mkdirSync(path.dirname(target), { recursive: true })
        fs.writeFileSync(target, contents)
    }
    console.log(folder)
}

if (require.main === module && process.argv.length === 3 && process.argv[2] === '--version') {
    console.log('Hapanta ' + version)
} else if (require.main === module) {
    write('Hapanta.tmbundle', bundle())
    write('vscode', extension())
}

module.exports = { bundle, extension }
