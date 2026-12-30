"""Native exception, cleanup and structured task conformance."""
import resource
import subprocess
import tempfile
from pathlib import Path

from backend import cap, compile_one
from native import compare, invoke


def parity(label, source, expected=None):
    case = dict(id=label, source=source)
    if expected is not None:
        case['expected'] = expected
    compare(case)


def small_stack():
    resource.setrlimit(resource.RLIMIT_STACK, (512 << 10, 512 << 10))


depth = """depth(n: Int): Int -> {
    when n == 0 { give 0 }
    give depth(n - 1)
}
"""
parity('finite-depth', depth + 'out depth(4096)', '0\n')
parity('call-escape', """tag(n: Int): String -> "value " + str(n)
saved := ""
3 times { saved = tag(42) }
out saved""", 'value 42\n')
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    for source in (depth + 'out depth(10000000)',
                   'left(): Int -> right()\nright(): Int -> left()\nout left()'):
        exe = compile_one(work, source)
        for limit in (None, small_stack):
            p = subprocess.run([exe], capture_output=True, timeout=15, preexec_fn=limit)
            assert p.returncode == 1 and not p.stdout, p
            assert p.stderr.startswith(b'R304  main.ork:') and b'stack' in p.stderr, p
    exe = compile_one(work, depth + """2 times {
    try { out depth(10000000) } catch e { out e }
}
out depth(10)""")
    p = subprocess.run([exe], capture_output=True, timeout=15, preexec_fn=small_stack)
    assert (p.returncode, p.stdout, p.stderr) == (0, b'R304\nR304\n0\n', b''), p


parity('nested', '''proses(n: Int): Int -> {
    when n == 0 { raise "terlalu kecil" }
    give proses(n - 1)
}
data := [[1, 2]]
try {
    data[0][0] = 9
    try {
        data[0][1] = 7
        out proses(5)
    } catch isi {
        out data[0][0]
        out data[0][1]
        raise "lagi {isi}"
    }
} catch alasan {
    out alasan
}
out data[0][0]
''', '9\n2\nR308 lagi R308 terlalu kecil\n1\n')
parity('jump', '''i := 0
loop {
    try {
        i = i + 1
        when i < 3 { next }
        break
    } catch e { out "salah" }
}
out i
try {
    3 times { break }
    out 1 / 0
} catch pesan { out pesan }
''', '3\nR301 Pembagi nol\n')
parity('normal-return', '''pilih(n: Int): Int -> {
    try { give 12 / n } catch info { give 0 }
}
out pilih(4)
out pilih(0)
''', '3\n0\n')
parity('uncaught', 'raise "gagal 🙂"')
parity('loop-rollback', """xs := [[1]]
3 times {
    try {
        xs[0][0] = 9
        raise "undo"
    } catch e { out xs[0][0] }
}
""", '1\n1\n1\n')
parity('loop-escape', """saved := ""
3 times {
    try { raise "keep" } catch e { saved = e }
}
try { raise "overwrite" } catch e { out e }
out saved
""", 'R308 overwrite\nR308 keep\n')
parity('loop-success', """n := 0
3 times {
    try {
        n = n + 1
        next
    } catch e { stop 3 }
}
out n
try { raise "done" } catch e { out e }
""", '3\nR308 done\n')
parity('uncaught-after-try', 'try { out 1 } catch e { out e }\nraise "dua"')
parity('stop', 'try { stop 8 } catch e { out e }')
for idx, statement in enumerate([
        'out 1 / 0', 'x: u8 := 255\nx = x + 1', 'out [1][5]',
        '(-1) times { out 1 }', 'out ask "nama? "', 'n := int("xyz")',
        'stop 126', 'raise "tidak berhasil"']):
    parity(f'error-{idx}', 'try {\n' + statement + '\n} catch err { out err }\nout 42')
parity('tasks', '''gagal(n: Int) -> {
    when n == 1 { wait 50ms }
    raise "gagal {n}"
}
akhir() -> { out "selesai" }
try {
    together {
        gagal(1)
        gagal(2)
        akhir()
    }
} catch pesan { out pesan }
''', 'selesai\nR308 gagal 1\n')
parity('task-local-try', '''tes() -> {
    try { out 1 / 0 } catch e { out e }
}
together { tes() }
out "OK"''', 'R301 Pembagi nol\nOK\n')
parity('nested-tasks', '''a() -> { out 1 }
b() -> { together { a() } }
try { together { b() } } catch e { out e }
''', 'R309 together bertingkat tidak didukung\n')
parity('worker-input', '''baca() -> { out ask ">" }
try { together { baca() } } catch e { out e }
''', 'R309 ask tidak tersedia dalam tugas\n')
parity('child-stop', 'selesai() -> { stop 0 }\ntogether { selesai() }\nout 9', '')
parity('task-uncaught', 'tes() -> { raise "error" }\ntogether { tes() }')
parity('large-error', '''gagal() -> {
    teks := "a"
    17 times { teks = teks + teks }
    raise teks
}
try { together { gagal() } } catch e { out len(e) }
''', '131077\n')

# Each task must observe the other's marker before returning. This would
# fail if calls were serialized, without depending on comparing wall times.
parity('mutual-barrier', '''use file
rendezvous(own: String, other: String) -> {
    when not file.create(own, "ready") { stop 3 }
    200 times {
        when file.exists(other) { give }
        wait 10ms
    }
    stop 4
}
together {
    rendezvous("left", "right")
    rendezvous("right", "left")
}
out "ready"
''', 'ready\n')
parity('nested-break', '''x := 0
loop {
    try {
        try {
            x = 9
            break
        } catch e { stop 4 }
    } catch e { stop 5 }
}
out x
raise "outside"''')
parity('child-embedded-nul', '''failTask() -> { raise "a\x00b" }
try { together { failTask() } } catch err { out err }
''', 'R308 a\x00b\n')
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    exe = compile_one(work, '''gagal() -> { raise "ulang" }
n := 0
3000 times {
    try { gagal() } catch e { n = n + 1 }
}
out n''')
    p = subprocess.run([exe], cwd=tmp, capture_output=True, timeout=15, preexec_fn=cap)
    assert (p.returncode, p.stdout, p.stderr) == (0, b'3000\n', b''), p
    exe = compile_one(work, '''lapor(x: Int) -> { out x }
together {
''' + ''.join(f'    lapor({i})\n' for i in range(16)) + '}\n')
    status, out, err = invoke(work, exe)
    assert status == 0 and not err and sorted(map(int, out.splitlines())) == list(range(16))
    exe = compile_one(work, 'a() -> { wait 1ms }\n40 times { together { a() } }\nout 42')
    def limit_files():
        resource.setrlimit(resource.RLIMIT_NOFILE, (8, 8))
    p = subprocess.run([exe], cwd=tmp, capture_output=True, timeout=10, preexec_fn=limit_files)
    assert (p.returncode, p.stdout, p.stderr) == (0, b'42\n', b''), p
    exe = compile_one(work, '''a() -> { out 1 }
try { together { a() } } catch e { out e }
out 42''')
    def no_spare_files():
        resource.setrlimit(resource.RLIMIT_NOFILE, (3, 3))
    p = subprocess.run([exe], cwd=tmp, capture_output=True, timeout=10, preexec_fn=no_spare_files)
    assert (p.returncode, p.stdout, p.stderr) == (0, b'R309 Tugas tidak dapat diselesaikan\n42\n', b''), p
print('Native exceptions, isolated tasks, deterministic join, memory and descriptor caps passed')
