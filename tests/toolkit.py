"""Public CLI integration tests. Only temporary files and loopback sockets."""
from pathlib import Path
from tempfile import TemporaryDirectory
import socket
import subprocess

orku = Path(__file__).resolve().parents[1] / 'orku'


def run(*args, status=0):
    result = subprocess.run(args, cwd=work, capture_output=True, text=True, timeout=15)
    assert result.returncode == status, (args, result)
    return result


def write(source):
    (work / 'main.ork').write_text(source)


def parity(source, expected):
    write(source)
    run(orku, 'check', 'main.ork')
    run(orku, 'build', 'main.ork')
    for cmd in [(orku, 'run', 'main.ork'), ('./main',)]:
        result = run(*cmd)
        assert result.stdout == expected and not result.stderr, result


with TemporaryDirectory() as temp:
    work = Path(temp)
    parity(r'''use string
use math
use file
use json
use time
out string.trim(" a\t ")
out string.upper("MiXeD é")
out string.lower("ABC")
out string.contains("A🙂", "🙂")
out string.at("🙂éa",1)
out math.sign(-99)
out time.now() > 0
out file.exists("main.ork")
out json.valid("{{\"x\":[null, true, -1.25e-3]}}")
out json.valid("[0,]")
out json.valid("01")
out json.valid("\"bad\\q\"")
out json.quote("a\nb")
''', 'a\nMIXED é\nabc\ntrue\né\n-1\ntrue\ntrue\ntrue\nfalse\nfalse\nfalse\n"a\\u000ab"\n')
    write('use file\nout file.create("new", "data")\nout file.create("new", "other")\n')
    run(orku, 'check', 'main.ork')
    run(orku, 'build', 'main.ork')
    assert not (work / 'new').exists()
    for cmd in [(orku, 'run', 'main.ork'), ('./main',)]:
        assert run(*cmd).stdout == 'true\nfalse\n'
        assert (work / 'new').read_text() == 'data'
        (work / 'new').unlink()

    write('use string\nout string.at("a",-1)\n')
    run(orku, 'build', 'main.ork')
    for cmd in [(orku, 'run', 'main.ork'), ('./main',)]:
        assert 'R303' in run(*cmd, status=1).stderr

    (work / 'helper.ork').write_text('use math\npositif(x: Int) -> math.abs(x)\n')
    (work / 'lib.ork').write_text('use "helper.ork"\ndua(x: Int) -> positif(x) * 2\n')
    parity('use "lib.ork"\nuse "helper.ork"\nout dua(-5)\n', '10\n')
    (work / 'helper.ork').write_text('use "lib.ork"\n')
    assert 'siklik' in run(orku, 'check', 'main.ork', status=2).stderr
    (work / 'helper.ork').write_text('out "efek"\n')
    assert 'E010' in run(orku, 'check', 'main.ork', status=2).stderr

    run(orku, 'init')
    run(orku, 'init', status=2)
    (work / 'harga.ork').write_text('diskon(x: Int) -> x - 5\n')
    run(orku, 'add', 'harga.ork')
    run(orku, 'add', 'harga.ork', status=2)
    run(orku, 'install')
    (work / 'harga.ork').unlink()
    run(orku, 'install', status=2)
    parity('use harga\nout diskon(20)\n', '15\n')
    write('''x := 7
try {
    x = 8
    out 1 / 0
} catch reason {
    out reason
}
out x
try {
    raise "gagal"
} catch why {
    out why
}
''')
    assert run(orku, 'run', 'main.ork').stdout == 'R301 Pembagi nol\n7\nR308 gagal\n'
    run(orku, 'build', 'main.ork')
    assert run('./main').stdout == 'R301 Pembagi nol\n7\nR308 gagal\n'
    write('try { out missing } catch err { out err }\n')
    assert 'E101' in run(orku, 'check', 'main.ork', status=2).stderr
    write('''gagal() -> { raise "awal" }
selesai() -> {
    wait 20ms
    out "selesai"
}
try {
    together {
        gagal()
        selesai()
    }
} catch err {
    out err
}
''')
    assert run(orku, 'run', 'main.ork').stdout == 'selesai\nR308 awal\n'
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    write('''use http
server() -> {
    out http.serve(PORT, "Halo Orku")
}
client() -> {
    wait 100ms
    body := http.get(PORT, "/") else { stop 4 }
    out body
}
together {
    server()
    client()
}
'''.replace('PORT', str(port)))
    run(orku, 'check', 'main.ork')
    assert sorted(run(orku, 'run', 'main.ork').stdout.splitlines()) == ['Halo Orku', 'true']
    # Hosted-only in the preview. The Orku backend now emits static HTTP binaries.
    run(orku, 'build', 'main.ork')
    assert sorted(run('./main').stdout.splitlines()) == ['Halo Orku', 'true']
    write('use http\nbody := http.get(0, "/") else { stop 7 }\n')
    run(orku, 'run', 'main.ork', status=7)
print('Standard library, modules, packages, exceptions, tasks and HTTP passed')
