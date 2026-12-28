"""Exercise HTTPS, bearer middleware, WS/WSS and shutdown with independent clients."""
import base64
import hashlib
import http.client
import os
from pathlib import Path
import secrets
import socket
import ssl
import struct
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / 'orku'
source = (ROOT / 'examples/secure_api.ork').read_text()
secret = secrets.token_urlsafe(36)
auth = 'Bearer ' + secret


def cli(cmd, code, rc, env=None):
    (work / 'run.ork').write_text(code)
    p = subprocess.run([CLI, cmd, 'run.ork'], cwd=work, capture_output=True,
                       text=True, timeout=10, env=env)
    assert p.returncode == rc, p
    assert secret not in p.stderr
    return p.stderr


def launch(code, count):
    global server, port
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]
    program = code.replace('8443, 100', f'{port}, {count}')
    assert program != code
    cli('check', program, 0)
    cmd = [CLI, 'run', 'run.ork']
    if os.environ.get('ORKU_STANDALONE') == '1':
        subprocess.run([CLI, 'build', 'run.ork'], cwd=work, check=True, timeout=10)
        (work / 'run.ork').unlink()
        cmd = [work / 'run']
    server = subprocess.Popen(cmd, cwd=work, env=env,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)


def end(count):
    out, err = server.communicate(timeout=8)
    assert (server.returncode, out, err) == (0, str(count)+'\n', ''), (server.returncode, out, err)


def connect(tls=True):
    end_time = time.monotonic() + 4
    while True:
        try:
            sock = socket.create_connection(('127.0.0.1', port), timeout=4)
            return context.wrap_socket(sock, server_hostname='localhost') if tls else sock
        except ConnectionRefusedError:
            if server.poll() is not None or time.monotonic() > end_time:
                raise RuntimeError(server.communicate(timeout=6))
            time.sleep(.03)


def check_http(token, expected):
    with connect() as sock:
        header = 'Authorization: '+token+'\r\n' if token else ''
        sock.sendall(('GET /status HTTP/1.1\r\nHost: localhost\r\n'+header+'\r\n').encode())
        response = http.client.HTTPResponse(sock)
        response.begin()
        assert response.status == expected, response.status
        if expected == 401:
            assert response.getheader('WWW-Authenticate') == 'Bearer'
            assert response.read() == b'Unauthorized'
        else:
            assert response.read() == b'Orku siap'


def handshake(tls=True, expected=101, token=auth, origin=None, key=None):
    s = connect(tls)
    key = key or base64.b64encode(os.urandom(16)).decode()
    h = (f'GET /pesan/utama HTTP/1.1\r\nHost: localhost:{port}\r\n'
         f'Upgrade: websocket\r\nConnection: keep-alive, Upgrade\r\n'
         f'Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n')
    if token:
        h += f'Authorization: {token}\r\n'
    if origin:
        h += f'Origin: {origin}\r\n'
    s.sendall((h+'\r\n').encode())
    stream = s.makefile('rb')
    status = stream.readline().split()
    assert int(status[1]) == expected, status
    headers = http.client.parse_headers(stream)
    if expected != 101:
        stream.close()
        s.close()
        return
    expected_key = hashlib.sha1((key+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()
    assert headers['Sec-WebSocket-Accept'] == base64.b64encode(expected_key).decode()
    return s, stream


def frame(op, data=b'', final=True):
    mask = os.urandom(4)
    length = len(data)
    size = bytes([128+length]) if length<126 else (
        b'\xfe'+struct.pack('!H',length) if length<=65535 else b'\xff'+struct.pack('!Q',length))
    return bytes([op+(128 if final else 0)])+size+mask+bytes(x^mask[i%4] for i,x in enumerate(data))


def read(stream):
    op, n = stream.read(2)
    assert op & 128 and not n & 128
    if n in (126,127):
        n = int.from_bytes(stream.read(2 if n==126 else 8), 'big')
    return op&15, stream.read(n)


def exercise(tls):
    s, stream = handshake(tls=tls, token=auth if tls else None)
    with s, stream:
        s.sendall(frame(1, b'ha', False)+frame(9,b'ping')+frame(0,'lo 🙂'.encode()))
        assert read(stream) == (10, b'ping')
        assert read(stream) == (1, 'utama: halo 🙂'.encode())
        for n in (180, 66000):
            s.sendall(frame(1, b'x'*n))
            assert read(stream) == (1, b'utama: '+b'x'*n)
        s.sendall(frame(8, b'\x03\xe8'))
        assert read(stream) == (8, b'\x03\xe8')


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    env = {**os.environ, 'ORKU_API_TOKEN': secret}
    cli('check', source, 0, {})
    cli('build', source, 0, {})
    assert 'R313' in cli('run', source, 1, env)
    subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1',
                    '-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost',
                    '-keyout','key.pem','-out','cert.pem'], cwd=work, capture_output=True, check=True)
    context = ssl.create_default_context(cafile=str(work/'cert.pem'))
    assert 'R314' in cli('run',source,1,{})
    plain = source.replace('web.https(8443, 100, "cert.pem", "key.pem")','web.serve(8443, 100)')
    assert 'R314' in cli('run',plain,1,env)
    assert 'R313' in cli('run',source.replace('key.pem','cert.pem'),1,env)
    launch(source, 12)
    try:
        check_http('',401)
        check_http('Bearer '+secrets.token_urlsafe(36),401)
        check_http(auth,200)
        handshake(expected=401, token=None)
        handshake(expected=403, origin='https://unrelated.invalid')
        handshake(expected=400, key='bad')
        exercise(True)
        for data, code in [(b'\x81\x00',1002),(frame(2,b'bytes'),1003),(frame(1,b'\xff'),1007),
                           (b'\x81\xff'+struct.pack('!Q',1048577),1009)]:
            s, stream = handshake()
            with s, stream:
                s.sendall(data)
                assert read(stream) == (8,struct.pack('!H',code))
        check_http(auth,200)
        end(12)
    finally:
        if server.poll() is None:
            server.kill()
            server.wait()
    launch(plain.replace('web.requireBearer("ORKU_API_TOKEN")',''),1)
    try:
        exercise(False)
        end(1)
    finally:
        if server.poll() is None:
            server.kill()
            server.wait()
print('TLS, bearer, WS/WSS upgrades, fragmented UTF-8, ping, close and frame limits passed')
