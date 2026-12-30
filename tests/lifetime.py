"""Exercise native object lifetimes in separate address-limited processes."""
from pathlib import Path
import resource
import socketserver
import subprocess
from tempfile import TemporaryDirectory
from threading import Thread
from run import ROOT


def cap():
    resource.setrlimit(resource.RLIMIT_AS, (64 << 20, 64 << 20))
    resource.setrlimit(resource.RLIMIT_NOFILE, (32, 32))


def exercise(name, source, expected):
    with TemporaryDirectory() as tmp:
        Path(tmp, 'main.ork').write_text(source)
        subprocess.run([ROOT/'orku', 'build', 'main.ork', '-o', 'app'], cwd=tmp, check=True)
        p = subprocess.run(['./app'], cwd=tmp, capture_output=True, timeout=35, preexec_fn=cap)
        print(name, p.returncode, p.stdout[:80], p.stderr[:80])
        return (p.returncode, p.stdout, p.stderr) == (0, expected, b'')


class Reply(socketserver.StreamRequestHandler):
    def handle(self):
        path = self.rfile.readline().split()[1]
        while self.rfile.readline().strip():
            pass
        if path == b'/invalid':
            self.wfile.write(b'HTTP/1.0 200 OK\r\nContent-Length: 4\r\n\r\nx')
            return
        body = b'first' if path == b'/keep' else b'x'
        self.wfile.write(b'HTTP/1.0 200 OK\r\nContent-Length: %d\r\n\r\n%s' % (len(body), body))


def main():
    results = []
    results.append(exercise('function-calls', """inc(x: Int): Int -> x + 1
n := 0
10000000 times { n = inc(n) }
out n
""", b'10000000\n'))
    results.append(exercise('nested-calls', """inc(x: Int): Int -> x + 1
twice(x: Int): Int -> inc(inc(x))
n := 0
1000000 times { n = twice(n) }
out n
""", b'2000000\n'))
    results.append(exercise('scalar', '''n := 0
before := n
2000000 times { n = n + 1 }
out n
out before
''', b'2000000\n0\n'))
    results.append(exercise('objects', '''type Item { name String }
n := 0
saved := [Item {name: "lama"}]
1000000 times {
    item := Item {name: "Or" + "ku"}
    xs := [item]
    opt := some(xs)
    when not present(opt) { stop 5 }
    n = n + len(xs[0].name)
}
out n
out saved[0].name
''', b'4000000\nlama\n'))
    results.append(exercise('caught-index', """xs := [3, 4]
n := 0
1000000 times {
    try { out xs[int("oops")] } catch e { n = n + 1 }
}
out n
out xs[1]
""", b'1000000\n4\n'))
    results.append(exercise('nested-continue', """n := 0
2000000 times {
    try {
        try { raise "inner" } catch inner { raise inner }
    } catch outer {
        when outer != "R308 R308 inner" { stop 3 }
        n = n + 1
        next
    }
}
out n
try { raise "after" } catch e { out e }
""", b'2000000\nR308 after\n'))
    results.append(exercise('handler', '''2000000 times {
    try {} catch e { stop 4 }
}
try { raise "akhir" } catch e {
    try { raise "dalam" } catch inner { out inner }
    out e
}
''', b'R308 dalam\nR308 akhir\n'))
    with socketserver.TCPServer(('127.0.0.1', 0), Reply) as server:
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            results.append(exercise('http', '''use http
rejected(): Bool -> {
    bad := http.get(PORT, "/invalid") else { give true }
    give false
}
first := http.get(PORT, "/keep") else { stop 2 }
128 times {
    body := http.get(PORT, "/short") else { stop 3 }
    when body != "x" { stop 4 }
}
128 times {
    when not rejected() { stop 5 }
}
last := http.get(PORT, "/short") else { stop 6 }
when last != "x" { stop 7 }
out first
'''.replace('PORT', str(server.server_address[1])), b'first\n'))
        finally:
            server.shutdown()
            thread.join()
    assert all(results), results


if __name__ == '__main__':
    main()
