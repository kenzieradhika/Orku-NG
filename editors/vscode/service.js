'use strict';
const {execFile} = require('node:child_process');
const {fileURLToPath} = require('node:url');

function compiler(args, text) {
    return new Promise((resolve, reject) => {
        const child = execFile(process.env.ORKU_BIN || 'orku', args,
            {timeout: 10000, maxBuffer: 8 * 1024 * 1024, encoding: 'utf8'},
            (error, stdout, stderr) => {
                if (error && (error.killed || typeof error.code !== 'number'))
                    return reject(error);
                resolve({status: error?.code || 0, stdout, stderr});
            });
        child.stdin.on('error', err => {
            if (err.code !== 'EPIPE') reject(err);
        });
        child.stdin.end(text);
    });
}

function range(text) {
    const lines = text.split('\n');
    return {start: {line: 0, character: 0}, end: {line: lines.length - 1, character: lines.at(-1).length}};
}

async function format(text) {
    const result = await compiler(['fmt', '-'], text);
    if (result.status) throw new Error(result.stderr.trim());
    return result.stdout === text ? [] : [{range: range(text), newText: result.stdout}];
}

async function diagnostics(uri, text) {
    if (!uri.startsWith('file:')) return [];
    const result = await compiler(['check', '--stdin', fileURLToPath(uri)], text);
    if (!result.status) return [];
    const match = result.stderr.match(/^([ER]\d+)  .*?:(\d+):(\d+)  (.*)/);
    const lines = text.split(/\r?\n/);
    const line = Math.max(0, Math.min(lines.length - 1, Number(match?.[2] || 1) - 1));
    // Orku columns count Unicode code points. LSP clients expect UTF-16 units.
    const points = Array.from(lines[line]);
    const index = Math.max(0, Number(match?.[3] || 1) - 1);
    const character = points.slice(0, index).join('').length;
    return [{
        severity: 1, source: 'orku', code: match?.[1] || 'CLI',
        message: match?.[4] || result.stderr.trim() || 'Pemeriksaan gagal',
        range: {start: {line, character}, end: {line, character: character + (points[index]?.length || 0)}}
    }];
}
module.exports = {format, diagnostics};
