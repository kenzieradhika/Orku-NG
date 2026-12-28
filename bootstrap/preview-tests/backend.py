"""IR, ELF, decimal, and allocation regressions for the direct Linux backend."""
import decimal
import random
import resource
import subprocess
import tempfile
from pathlib import Path

from native import ORKU, compare, invoke


def cap():
    resource.setrlimit(resource.RLIMIT_AS, (8 << 20, 8 << 20))


def compile_one(directory, source):
    src = directory / "main.ork"
    src.write_text(source)
    assert invoke(directory, ORKU, "build", src.name, env={"PATH": ""}) == (0, b"", b"")
    src.unlink()
    return directory / "main"


def test_ir(directory):
    src = directory / "fold.ork"
    src.write_text('when false { out 1 / 0 }\nout 2 + 3 * 4')
    status, ir, err = invoke(directory, ORKU, "ir", src.name)
    assert not status and not err
    assert b"imm=14 " in ir and b"Binary" not in ir and ir.count(b"Print") == 1
    src.write_text("out 1 / 0")
    assert b"Binary" in invoke(directory, ORKU, "ir", src.name)[1]
    src.write_text('out 0.5 * 4.0\nout -(2 + 3)\nout not true\nout "a" + "b"')
    status, ir, err = invoke(directory, ORKU, "ir", src.name)
    assert not status and not err
    assert b"Binary" not in ir and b"Neg " not in ir and ir.count(b"  Text ") == 1, ir
    src.unlink()


def test_storage(directory):
    # Frame and collection churn would consume hundreds of MB if never freed.
    source = """type Row { values [Int] }
update(i: Int): Int -> {
    first := Row { values: [1, 2] }
    second := first
    second.values[0] = i
    give first.values[0] + second.values[0]
}
total := 0
1..10000 each i {
    total = total + update(i)
}
out total"""
    exe = compile_one(directory, source)
    original = exe.read_bytes()
    assert compile_one(directory, source).read_bytes() == original
    result = subprocess.run([exe], cwd=directory, preexec_fn=cap, env={"PATH": ""},
                            timeout=30, capture_output=True)
    assert result.returncode == 0 and result.stdout == b"50015000\n", result
    headers = subprocess.check_output(["readelf", "-lW", exe])
    assert b'RWE' not in headers and b'INTERP' not in headers and b'DYNAMIC' not in headers
    assert b'GNU_STACK' in headers and b'LOAD' in headers


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        test_ir(Path(tmp))
        test_storage(Path(tmp))
    rng = random.Random(37)
    values = [format(decimal.Decimal(str(rng.random() * 10.0**rng.randint(-100, 100))), 'f')
              for _ in range(100)]
    source = '\n'.join('out '+x+('' if '.' in x else '.0') for x in values)
    compare(dict(id='decimal-100', source=source))
    compare(dict(id='read-utf8', source='use file\nout "start"\ns := file.read("x")\nout len(s)',
                 files={"x": "🌊a"*8192}, expected="start\n16384\n"))
    compare(dict(id='nested-cow', source="""a := [[1,2],[3,4]]
b := a
b[0][1] = 5
out a[0][1]
out b[0][1]""", expected="2\n5\n"))
    compare(dict(id='signed-limits', source="""out -9223372036854775808 % -1
out 0.1 + 0.2
9223372036854775807..9223372036854775807 each n { out n }""",
        expected="0\n0.30000000000000004\n9223372036854775807\n"))
    compare(dict(id='fold-exec', source='out 0.5 * 4.0\nout -(2 + 3)\nout not true\nout "a" + "b"',
                  expected="2.0\n-5\nfalse\nab\n"))
    print("IR folding, preserved traps, deterministic ELF, 8 MiB storage cap and runtime parity passed")
