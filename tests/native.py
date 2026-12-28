"""Compare checked, interpreted and native execution in isolated working directories."""
import json
import os
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from regression import cases as regressions
from run import ROOT

ORKU = ROOT / "orku"


def invoke(cwd, *cmd, data=b'', env=None):
    p = subprocess.run(cmd, cwd=cwd, input=data, env=env,
                       capture_output=True, timeout=30)
    return p.returncode, p.stdout, p.stderr


def compare(case):
    with tempfile.TemporaryDirectory() as tmp, tempfile.TemporaryDirectory() as target:
        src = Path(tmp, "main.ork")
        src.write_text(case["source"], encoding="utf-8")
        for name, content in case.get("files", {}).items():
            assert Path(name).name == name
            for directory in (tmp, target):
                Path(directory, name).write_text(content, encoding="utf-8")
        data = case.get("stdin", "").encode()
        args = tuple(case.get("args", ()))
        ref = invoke(tmp, ORKU, "run", src.name, *args, data=data)
        build = invoke(tmp, ORKU, "build", src.name, env={"PATH": ""})
        exe = Path(tmp, "main")
        if (case.get("diagnostic") or "").startswith("E"):
            assert build == ref and build[0] == 2 and not exe.exists(), (case["id"], build, ref)
            return False
        assert build == (0, b'', b''), (case["id"], build)
        src.unlink()
        binary = exe.rename(Path(target, "standalone"))
        headers = subprocess.check_output(["readelf", "-lW", binary])
        assert b"INTERP" not in headers and b"DYNAMIC" not in headers
        actual = invoke(target, binary, *args, data=data, env={"PATH": ""})
        assert actual == ref, (case["id"], actual, ref)
        if "expected" in case:
            assert actual == (0, case["expected"].encode(), b''), (case["id"], actual)
        return True


def cli():
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp, "a b.ork")
        source.write_text('out "OK"')
        dest = Path(tmp, "bin $HOME; test")
        args = (ORKU, "build", source.name, "-o", dest.name)
        assert invoke(tmp, *args)[0] == 0
        assert invoke(tmp, dest) == (0, b'OK\n', b'')
        source.write_text('out "new"')
        assert invoke(tmp, *args)[0] == 0
        assert invoke(tmp, dest) == (0, b'new\n', b'')
        assert invoke(tmp, *args, env={"PATH": ""})[0] == 0
        assert invoke(tmp, dest) == (0, b'new\n', b'')
        source.write_text("out missing")
        assert invoke(tmp, *args)[0] == 2
        assert invoke(tmp, dest) == (0, b'new\n', b'')
        source.write_text('out "OK"')
        for protected in (source, Path(tmp, "notes")):
            protected.write_text('out "OK"')
            assert invoke(tmp, *args[:-1], protected.name)[0] != 0
            assert protected.read_text() == 'out "OK"'
        dest.write_bytes(b"\x7fELF" + bytes(100))
        assert invoke(tmp, *args)[0] != 0
        assert dest.read_bytes() == b"\x7fELF" + bytes(100)
        dest.unlink()
        dest.symlink_to(source)
        assert invoke(tmp, *args)[0] != 0
        assert dest.is_symlink()
        assert not list(Path(tmp).glob('.orku-*'))
        source.write_text('out 1 + "a"')
        status, out, err = invoke(tmp, ORKU, "check", source.name)
        assert status == 2 and out == b"" and b'out 1 + "a"\n' in err and b"^" in err
        assert invoke(tmp, ORKU, "--version") == (0, b"orku 0.1.0-alpha.11-native\n", b"")
        status, out, err = invoke(tmp, ORKU, "--help")
        assert status == 0 and b"Usage:" in out and err == b""
        status, out, err = invoke(tmp, ORKU, "build", source.name, "-o")
        assert status == 2 and out == b"" and b"Usage:" in err
        status, out, err = invoke(tmp, ORKU, "ir", source.name, "extra")
        assert status == 2 and out == b"" and b"Usage:" in err


extra = [
    ("effects", '''trace(x: Int): Int -> {
    out x
    give x
}
sum(a, b) -> a + b
out sum(trace(1), trace(2))
out false and (trace(3) == 3)
wait 0ms''', "1\n2\n3\nfalse\n"),
    ("record-list", '''type Item { n u8 }
xs: [Item] := [Item { n: 2 }]
xs[0].n = 3
xs each x { out "{x.n}" }''', "3\n"),
    ("empty-list", '''xs: [[u8]] := [[], [1, 2]]
out len(xs[0])
out xs[1][1]''', "0\n2\n"),
    ("float-neg", '''x := 3.5
out -x
out not false''', "-3.5\ntrue\n"),
    ("escapes", r'''out "a\\b\" {{}} 世界"''', 'a\\b" {} 世界\n'),
    ("branch", '''loop {
    check 5 {
        5 => break
        _ => stop 1
    }
}
out 7''', '7\n'),
    ("generic", '''twice(x) -> x + x
out twice("a")
out twice(4)''', "aa\n8\n"),
    ("result", '''n := 0
n = int("42") else { stop 2 }
out n''', "42\n"),
]

if __name__ == "__main__":
    spec = json.loads((ROOT/"tests/Orku-cases-v0.1.json").read_text(encoding="utf-8"))
    cases = spec["cases"] + regressions + [
        dict(id=name, source=source, expected=expected) for name, source, expected in extra]
    with ThreadPoolExecutor(max_workers=min(4, os.cpu_count() or 1)) as pool:
        results = list(pool.map(compare, cases))
    print(f"Native: {sum(results)} static programs, {results.count(False)} rejected as expected")
    cli()
    print("CLI output paths, replacement and failed-build cleanup passed")
