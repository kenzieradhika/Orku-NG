"""Exercise real Content-Length framing, Unicode positions, unsaved edits and shutdown."""
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import os
import signal
import subprocess

root = Path(__file__).resolve().parents[1]


def send(method, params=None, ident=None):
    msg = {'jsonrpc': '2.0', 'method': method, 'params': params or {}}
    if ident is not None:
        msg['id'] = ident
    body = json.dumps(msg, ensure_ascii=False).encode()
    p.stdin.write(f'Content-Length: {len(body)}\r\n\r\n'.encode() + body[:4])
    p.stdin.flush()
    p.stdin.write(body[4:])
    p.stdin.flush()


def recv():
    header = p.stdout.readline()
    assert header.startswith(b'Content-Length: '), header
    assert p.stdout.readline() == b'\r\n'
    return json.loads(p.stdout.read(int(header.split()[1])))


def timeout(*_):
    raise TimeoutError('LSP response timed out')


signal.signal(signal.SIGALRM, timeout)
signal.alarm(15)
with TemporaryDirectory() as tmp:
    path = Path(tmp) / 'nama contoh.ork'
    path.write_text('out 42')
    uri = path.as_uri()
    doc = {'uri': uri}
    p = subprocess.Popen(['node', root / 'editors/vscode/lsp.js'], cwd=tmp,
                         env={**os.environ, 'ORKU_BIN': str(root / 'orku')},
                         stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        send('initialize', ident=1)
        assert recv()['result']['capabilities']['textDocumentSync'] == 1
        source = 'out "🙂" + hilang'
        send('textDocument/didOpen', {'textDocument': {**doc, 'text': source, 'version': 1}})
        issue = recv()['params']['diagnostics'][0]
        assert issue['code'] == 'E101' and issue['range']['start']['character'] == 11, issue
        send('textDocument/didChange', {'textDocument': {**doc, 'version': 2},
             'contentChanges': [{'text': 'use string\nout string.trim(" A ")'}]})
        assert not recv()['params']['diagnostics']
        send('textDocument/completion', {'textDocument': doc, 'position': {'line': 1, 'character': 11}}, 2)
        assert 'trim' in [item['label'] for item in recv()['result']]
        send('textDocument/formatting', {'textDocument': doc}, 3)
        assert recv()['result'][0]['newText'] == 'use string\nout string.trim(" A ")\n'
        assert path.read_text() == 'out 42'
        send('textDocument/didClose', {'textDocument': doc})
        assert recv()['params']['diagnostics'] == []
        send('shutdown', ident=4)
        assert recv()['result'] is None
        send('exit')
        assert p.wait(timeout=3) == 0
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
signal.alarm(0)
print('LSP diagnostics, Unicode offsets, completion, formatting and shutdown passed')
