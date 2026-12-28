'use strict';
const modules = {
    string: ['at(text, index)', 'upper(text)', 'lower(text)', 'trim(text)', 'contains(text, part)'],
    math: ['abs(x)', 'min(a, b)', 'max(a, b)', 'sign(x)'],
    file: ['read(path)', 'exists(path)', 'create(path, text)'],
    time: ['now()'],
    json: ['valid(text)', 'quote(text)'],
    http: ['serve(port, body)', 'get(port, path)']
};
const keywords = 'use type struct enum Option out ask give when otherwise check times each loop wait stop break next else try catch raise together and or not true false'.split(' ');

function suggestions(prefix, source) {
    const match = prefix.match(/\b(\w+)\.\w*$/);
    if (match) return Object.hasOwn(modules, match[1]) ? modules[match[1]] : [];
    const locals = Array.from(source.matchAll(/^\s*([a-z_]\w*)\s*(?::|\([^)]*\)\s*(?::\s*\w+\s*)?->)/gm), m => m[1]);
    return [...new Set([...keywords, ...Object.keys(modules), 'len(value)', 'int(text)', 'some(value)', 'none()', 'present(option)', 'valueOr(option, fallback)', ...locals])];
}

function activate(context) {
    const vscode = require('vscode');
    const provider = {
        provideCompletionItems(document, position) {
            const prefix = document.lineAt(position.line).text.slice(0, position.character);
            return suggestions(prefix, document.getText()).map(signature => {
                const [name, args] = signature.split('(');
                const kind = vscode.CompletionItemKind;
                const item = new vscode.CompletionItem(name, args ? kind.Function :
                    keywords.includes(name) ? kind.Keyword : kind.Variable);
                if (args) {
                    const snippet = new vscode.SnippetString().appendText(name + '(');
                    const params = args.slice(0, -1);
                    if (params) params.split(', ').forEach((param, i) => {
                        if (i) snippet.appendText(', ');
                        snippet.appendPlaceholder(param);
                    });
                    item.insertText = snippet.appendText(')');
                    item.detail = signature;
                }
                return item;
            });
        }
    };
    context.subscriptions.push(vscode.languages.registerCompletionItemProvider('orku', provider, '.'));
}
module.exports = {activate, suggestions};
