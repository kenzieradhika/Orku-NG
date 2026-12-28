'use strict';
const modules = {
    string: ['at(text, index)', 'upper(text)', 'lower(text)', 'trim(text)', 'contains(text, part)'],
    math: ['abs(x)', 'min(a, b)', 'max(a, b)', 'sign(x)'],
    file: ['read(path)', 'exists(path)', 'create(path, text)'],
    time: ['now()'],
    json: ['valid(text)', 'quote(text)', 'encode(value)', 'decode(text, model)'],
    web: ['route(method, path, handler)', 'before(filter)', 'serve(port, count)', 'https(port, count, cert, key)',
          'socket(path, handler)', 'requireBearer(envName)', 'header(name)',
          'status(code)', 'json(value)', 'render(template, record)'],
    mysql: ['query(profile, sql, params)', 'exec(profile, sql, params)'],
    postgres: ['query(profile, sql, params)', 'exec(profile, sql, params)'],
    sqlite: ['hasMany(db, table, foreignKey, source, model)', 'belongsTo(db, table, foreignKey, source, model)',
             'manyToMany(db, table, link, sourceKey, targetKey, source, model)',
             'migrate(path, version, statements)', 'exec(path, sql)', 'query(path, sql)',
             'all(path, table)', 'insert(path, table, record)', 'find(path, table, id, model)',
             'rows(path, table, model)', 'update(path, table, id, record)', 'delete(path, table, id)'],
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
    // Reuse the server's compiler adapters in the extension host without
    // requiring a second Node installation or a language-client dependency.
    const service = require('./service');
    const diagnostics = vscode.languages.createDiagnosticCollection('orku');
    const pending = new Map();
    function clear(doc) {
        clearTimeout(pending.get(doc));
        pending.delete(doc);
        diagnostics.delete(doc.uri);
    }
    function refresh(doc) {
        if (!vscode.workspace.isTrusted || doc.languageId !== 'orku' || doc.uri.scheme !== 'file') return;
        const version = doc.version;
        clearTimeout(pending.get(doc));
        pending.set(doc, setTimeout(async () => {
            pending.delete(doc);
            try {
                const issues = await service.diagnostics(doc.uri.toString(), doc.getText());
                if (doc.isClosed || doc.version !== version) return;
                diagnostics.set(doc.uri, issues.map(issue => {
                    const {start, end} = issue.range;
                    const d = new vscode.Diagnostic(new vscode.Range(start.line, start.character,
                        end.line, end.character), issue.message, vscode.DiagnosticSeverity.Error);
                    d.source = 'orku';
                    d.code = issue.code;
                    return d;
                }));
            } catch (e) {
                diagnostics.delete(doc.uri);
                console.warn('Orku diagnostics:', e.message);
            }
        }, 250));
    }
    context.subscriptions.push(diagnostics, vscode.workspace.onDidOpenTextDocument(refresh),
        vscode.workspace.onDidChangeTextDocument(e => refresh(e.document)),
        vscode.workspace.onDidCloseTextDocument(clear),
        vscode.workspace.onDidGrantWorkspaceTrust(() => vscode.workspace.textDocuments.forEach(refresh)),
        {dispose() { for (const timer of pending.values()) clearTimeout(timer); pending.clear(); }},
        vscode.languages.registerDocumentFormattingEditProvider('orku', {
            async provideDocumentFormattingEdits(doc, options, token) {
                if (!vscode.workspace.isTrusted) return [];
                const version = doc.version;
                const edits = await service.format(doc.getText());
                if (token.isCancellationRequested || doc.version !== version) return [];
                return edits.map(edit => vscode.TextEdit.replace(new vscode.Range(doc.positionAt(0),
                    doc.positionAt(doc.getText().length)), edit.newText));
            }
        }));
    vscode.workspace.textDocuments.forEach(refresh);
}
module.exports = {activate, suggestions};
