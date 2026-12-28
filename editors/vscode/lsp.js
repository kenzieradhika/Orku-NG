'use strict';
// Minimal stdio language server. Use full-document synchronization.
const {suggestions} = require('./extension');
const service = require('./service');
const documents = new Map();
let shutdown = false;
let initialized = false;
const limit = 8 * 1024 * 1024;
function send(message) {
    const body = Buffer.from(JSON.stringify({jsonrpc: '2.0', ...message}));
    process.stdout.write('Content-Length: ' + body.length + '\r\n\r\n');
    process.stdout.write(body);
}
const reply = (id, result) => send({id, result});
const error = (id, code, message) => send({id, error: {code, message}});
function publish(uri, diagnostics, version) {
    send({method: 'textDocument/publishDiagnostics', params: {uri, diagnostics, version}});
}
function update(doc, text) {
    if (typeof text !== 'string') return;
    const old = documents.get(doc.uri);
    if (old && doc.version <= old.version) return;
    clearTimeout(old?.timer);
    const current = {text, version: doc.version};
    documents.set(doc.uri, current);
    current.timer = setTimeout(async () => {
        try {
            const issues = await service.diagnostics(doc.uri, text);
            if (current === documents.get(doc.uri) && !shutdown) publish(doc.uri, issues, doc.version);
        } catch (e) {
            if (current === documents.get(doc.uri) && !shutdown)
                send({method: 'window/logMessage', params: {type: 1, message: e.message}});
        }
    }, 120);
}
async function dispatch({method, id, params = {}}) {
    if (method === 'exit') process.exit(shutdown ? 0 : 1);
    if (shutdown) return id === undefined ? undefined : error(id, -32600, 'Server stopped');
    if (method === 'initialize' && !initialized) {
        initialized = true;
        return reply(id, {capabilities: {textDocumentSync: 1, documentFormattingProvider: true,
            completionProvider: {triggerCharacters: ['.']}}});
    }
    if (!initialized) return id === undefined ? undefined : error(id, -32002, 'Initialize first');
    if (method === 'shutdown') {
        shutdown = true;
        for (const doc of documents.values()) clearTimeout(doc.timer);
        documents.clear();
        return reply(id, null);
    }
    const doc = params.textDocument;
    const current = documents.get(doc?.uri);
    if (method === 'textDocument/didOpen') return update(doc, doc.text);
    if (method === 'textDocument/didChange') return update(doc, params.contentChanges.at(-1)?.text);
    if (method === 'textDocument/didClose') {
        clearTimeout(current?.timer);
        documents.delete(doc.uri);
        return publish(doc.uri, []);
    }
    if (id === undefined) return;
    if (!['textDocument/completion', 'textDocument/formatting'].includes(method))
        return error(id, -32601, 'Method not found');
    if (!current) return error(id, -32602, 'Document not open');
    if (method === 'textDocument/formatting') {
        const edits = await service.format(current.text);
        if (documents.get(doc.uri) !== current) return error(id, -32801, 'Content modified');
        return reply(id, edits);
    }
    const position = params.position;
    const prefix = current.text.split('\n')[position.line].slice(0, position.character);
    return reply(id, suggestions(prefix, current.text).map(detail =>
        ({label: detail.split('(')[0], detail, kind: detail.includes('(') ? 3 : 6})));
}

let buffer = Buffer.alloc(0);
process.stdin.on('data', chunk => {
    buffer = Buffer.concat([buffer, chunk]);
    while (buffer.length) {
        const boundary = buffer.indexOf('\r\n\r\n');
        if (boundary < 0 && buffer.length <= 8192) return;
        if (boundary < 0 || boundary > 8192) process.exit(1);
        const header = buffer.subarray(0, boundary).toString('ascii');
        const length = Number(header.match(/^Content-Length:\s*(\d+)\s*$/im)?.[1]);
        if (!Number.isSafeInteger(length) || length > limit) process.exit(1);
        const end = boundary + 4 + length;
        if (buffer.length < end) return;
        const body = buffer.subarray(boundary + 4, end);
        buffer = buffer.subarray(end);
        let message;
        try { message = JSON.parse(body.toString()); }
        catch { error(null, -32700, 'Parse error'); continue; }
        if (!message || typeof message.method !== 'string') {
            error(null, -32600, 'Invalid request'); continue;
        }
        dispatch(message).catch(e => {
            if (message.id !== undefined) error(message.id, -32603, e.message);
        });
    }
});
