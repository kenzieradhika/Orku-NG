"""Hosted JSON, SQLite, HTTP routing and end-to-end menu API tests."""
from pathlib import Path
from tempfile import TemporaryDirectory
import http.client
import json
import socket
import sqlite3
import subprocess
import os
import time

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / 'orku'


def run(source, command='run', expected=0):
    (work / 'test.ork').write_text(source)
    p = subprocess.run([CLI, command, 'test.ork'], cwd=work, capture_output=True,
                       text=True, timeout=10)
    assert p.returncode == expected, p
    return p


def request(method, path, body=None, media='application/json'):
    limit = time.monotonic() + 4
    while True:
        client = http.client.HTTPConnection('127.0.0.1', port, timeout=4)
        try:
            client.request(method, path, body, {'Content-Type': media})
            response = client.getresponse()
            data = response.read().decode()
            if response.headers['Content-Type'].startswith('application/json'):
                data = json.loads(data)
            return response.status, data
        except ConnectionRefusedError:
            if server.poll() is not None or time.monotonic() > limit:
                raise RuntimeError(server.communicate(timeout=6))
            time.sleep(.025)
        finally:
            client.close()


def serve(source, count):
    global port, server
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]
    code = source.replace("web.serve(8080, 100)", f"web.serve({port}, {count})")
    assert code != source
    run(code, 'check')
    cmd = [CLI, 'run', 'test.ork']
    if os.environ.get('ORKU_STANDALONE') == '1':
        subprocess.run([CLI, 'build', 'test.ork'], cwd=work, check=True, timeout=10)
        (work / 'test.ork').unlink()
        cmd = [work / 'test']
    server = subprocess.Popen(cmd, cwd=work, text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def finish(count):
    out, err = server.communicate(timeout=8)
    assert (server.returncode, out, err) == (0, f'{count}\n', ''), (server.returncode, out, err)


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    source = (ROOT / 'examples/menu_api.ork').read_text()
    run(source, 'check')
    run(source, 'build')
    assert not (work / 'menu.db').exists()
    assert (work / 'test').is_file()
    serve(source, 13)
    try:
        assert request('GET', '/menu') == (200, [])
        assert request('POST', '/menu', b'{}', 'text/plain')[0] == 415
        assert request('POST', '/menu', b'{"nama":"Tea","harga":"5"}')[0] == 422
        assert request('POST', '/menu', b'{"nama":"Tea","harga":-5}')[0] == 422
        assert request('POST', '/menu', b'{"nama":"Tea","nama":"A","harga":5}')[0] == 422
        menu = {'nama': "Es 'Kopi' 🙂", 'harga': 12500}
        assert request('POST', '/menu', json.dumps(menu).encode()) == (201, {'id': 1})
        row = {'id': 1, **menu}
        assert request('GET', '/menu/1') == (200, row)
        assert request('GET', '/menu?all=true') == (200, [row])
        assert request('GET', '/menu/99')[0] == 404
        assert request('DELETE', '/menu')[0] == 405
        assert request('GET', '/tidak-ada')[0] == 404
        assert request('GET', '/') == (200, '<h1>Menu &amp; Harga</h1>')
        updated = {'nama': 'Wedang', 'harga': 8500}
        assert request('PUT', '/menu/1', json.dumps(updated).encode()) == (200, {'id': 1})
        finish(13)
    finally:
        if server.poll() is None:
            server.kill()
            server.wait()
    with sqlite3.connect(work / 'menu.db') as conn:
        assert conn.execute('select * from menu').fetchall() == [(1, updated['nama'], 8500)]
    serve(source, 5)
    try:
        assert request('GET', '/menu/1') == (200, {**updated, 'id': 1})
        assert request('GET', '/menu/abc')[0] == 400
        assert request('DELETE', '/menu/1') == (204, '')
        assert request('GET', '/menu/1')[0] == 404
        assert request('DELETE', '/menu/1')[0] == 404
        finish(5)
    finally:
        if server.poll() is None:
            server.kill()
            server.wait()
    with sqlite3.connect(work / 'menu.db') as conn:
        assert conn.execute('select count(*) from _orku_migrations').fetchone() == (1,)
    migration = '''use sqlite
out sqlite.migrate("two.db", "first", ["CREATE TABLE sample (id INTEGER)", "INSERT INTO absent VALUES (1)"])'''
    assert 'R311' in run(migration, expected=1).stderr
    with sqlite3.connect(work / 'two.db') as conn:
        assert not conn.execute("SELECT name FROM sqlite_master WHERE name='sample'").fetchall()
    good = migration.replace('absent', 'sample')
    assert run(good).stdout == 'true\n'
    assert run(good).stdout == 'false\n'
    assert 'R311' in run(good.replace('VALUES (1)', 'VALUES (2)'), expected=1).stderr
    assert 'R311' in run(good.replace('first', 'second').replace('CREATE TABLE sample (id INTEGER)', 'COMMIT'), expected=1).stderr
    assert 'R311' in run('use sqlite\nout sqlite.exec("two.db", "DELETE FROM sample; SELECT 1")', expected=1).stderr
    assert run('use sqlite\nout sqlite.all("two.db", "sample")').stdout == '[{"id":1}]\n'
    assert run('use sqlite\nout sqlite.exec("two.db", "UPDATE sample SET id=? WHERE id=?", [9,1])').stdout == '1\n'
    assert run('use sqlite\nout sqlite.query("two.db", "SELECT id FROM sample WHERE id=?", [9])').stdout == '[{"id":9}]\n'
    assert 'R311' in run('use sqlite\nout sqlite.query("two.db", "SELECT ?")', expected=1).stderr
    assert 'R311' in run('use sqlite\nout sqlite.all("two.db", "bad table")', expected=1).stderr
    shape = '''use json
enum State { Ok, Err }
type Data {
    name String
    number u8
    items [Int]
    ratio Float
    flag Bool
    note Option[String]
    state State
}
model := Data {
    name: ""
    number: 0
    items: []
    ratio: 0.0
    flag: false
    note: none()
    state: State.Ok
}
'''
    fields = {'name':'N\x00ä🙂', 'number':255, 'items':[1,2], 'ratio':2.25, 'flag':True, 'state':'State.Err'}
    for change, ok in [({}, True), ({'number':256}, False), ({'unknown':1}, False),
                       ({'state':'Missing'}, False), ({'items':[None]}, False),
                       ({'name':'\ud800'}, False), ({'flag':1}, False), ({'note':'ok'}, True)]:
        record = {**fields, **change}
        raw = json.dumps(json.dumps(record)).replace('{','{{').replace('}','}}')
        p = run(shape + 'value := json.decode(' + raw + ', model)\nout json.encode(value)')
        assert json.loads(p.stdout) == ({'note':None, **record} if ok else None), (p, record)
    assert 'E200' in run('use web\nwrong(n: Int) -> n\nweb.route("GET", "/", wrong)', 'check', 2).stderr
    run('use web\nf(a: String,b: String) -> a\nweb.route("GET", "/", f)', 'build')
print('Hosted HTTP API, typed JSON, SQL parameters, persistence and rollback passed')

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    program = '''use sqlite
use json
struct Item { title String }
db := "records.db"
sqlite.exec(db, "CREATE TABLE items (id INTEGER PRIMARY KEY, title TEXT NOT NULL)")
first := Item { title: "satu" }
second := Item { title: "dua" }
id := sqlite.insert(db, "items", first)
out sqlite.update(db, "items", id, second)
out json.encode(sqlite.find(db, "items", id, first))
out json.encode(sqlite.rows(db, "items", first))
out sqlite.delete(db, "items", id)
out present(sqlite.find(db, "items", id, first))
out sqlite.delete(db, "items", id)
'''
    assert run(program).stdout == '1\n{"title":"dua"}\n[{"title":"dua"}]\n1\nfalse\n0\n'
    assert 'E200' in run('use sqlite\nout sqlite.delete("records.db", "items", "1")', 'check', 2).stderr
    assert 'R311' in run('use sqlite\nout sqlite.delete("records.db", "bad table", 1)', expected=1).stderr
    server_code = '''use web
bad(body: String, param: String): String -> { raise "private error" }
good(body: String, param: String): String -> "ready"
web.route("GET", "/:id", bad)
web.route("GET", "/health", good)
out web.serve(8080, 100)'''
    serve(server_code, 5)
    try:
        assert request("GET", "/oops") == (500, 'Internal Server Error')
        assert request("GET", "/health") == (200, 'ready')
        for headers, expected_status in [
                (b'Content-Length: 1\r\nContent-Length: 2', 400),
                (b'Content-Length: 1048577', 413),
                (b'Transfer-Encoding: chunked', 400)]:
            with socket.create_connection(('127.0.0.1', port), timeout=3) as sock:
                sock.sendall(b'POST /health HTTP/1.1\r\nHost: localhost\r\n' + headers + b'\r\n\r\n')
                assert int(sock.makefile('rb').readline().split()[1]) == expected_status
        finish(5)
    finally:
        if server.poll() is None:
            server.kill()
            server.wait()
print('Record CRUD, request limits and handler error recovery passed')
