const assert = require('node:assert/strict');
const {suggestions} = require('../editors/vscode/extension');
const grammar = require('../editors/vscode/orku.tmLanguage.json');
require('../editors/vscode/language.json');
function validate(rule) {
    for (const k of ['begin', 'end', 'match']) if (rule[k]) new RegExp(rule[k]);
    for (const child of rule.patterns || []) validate(child);
}
validate(grammar);
assert(suggestions('out string.tr', '').includes('trim(text)'));
assert(suggestions('json.', '').includes('valid(text)'));
assert(suggestions('', 'harga := 5').includes('harga'));
assert(suggestions('', 'kali(n: Int): Int -> n * 2').includes('kali'));
assert.deepEqual(suggestions('unknown.', ''), []);
console.log('Editor grammar and completions passed');
