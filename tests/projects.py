"""Black-box tests for project commands, local imports and the native runtime."""
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / 'orku'


def run(*args, code=0, stdin='', binary=CLI):
    result = subprocess.run([binary, *args], cwd=work, input=stdin, text=True,
                            capture_output=True, timeout=10)
    assert result.returncode == code, (args, result)
    return result


def parity(expected, code=0, entry=None):
    args = [entry] if entry else []
    interpreted = run('run', *args, code=code)
    run('build', *args, '-o', 'app')
    native = run(binary=work / 'app', code=code)
    assert native.stdout == interpreted.stdout == expected, (native, interpreted)
    assert native.stderr == interpreted.stderr, (native, interpreted)
    return native.stderr


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    run('new', 'demo')
    run('new', 'demo', code=2)
    work /= 'demo'
    run('init', code=2)
    parity('Halo dari Orku!\n')
    assert 'Peak RSS' in run('run', '--profile').stderr
    assert 'Execution' in run('bench').stderr
    assert 'Runtime' in run('doctor').stdout
    assert 'siklus' in run('explain', 'E105').stdout
    assert run('repl', stdin='x := 2\nout x\nx = x + 1\nout x\n:reset\nout x\n').stdout == '2\n3\n'
    manifest = work / 'orku.toml'
    manifest.write_text('entry = "../secret.ork"')
    run('check', code=2)
    manifest.write_text('entry = "src/start.ork"')
    src = work / 'src'
    src.mkdir()
    main = src / 'start.ork'
    math = src / 'base.ork'
    math.write_text('use math\ninc(x: Int): Int -> math.abs(x) + 1')
    (src / 'left.ork').write_text('use "base.ork"\nleft(x: Int): Int -> inc(x)')
    (src / 'right.ork').write_text('use "./base.ork"\nright(x: Int): Int -> inc(x)')
    main.write_text('use "left.ork"\nuse "right.ork"\nout left(right(3))')
    parity('5\n')
    math.write_text('use "start.ork"')
    assert 'E105' in run('check', code=2).stderr
    math.write_text('out "bad"')
    assert 'E106' in run('check', code=2).stderr
    math.write_text('inc(x: Int): Int -> x / 0')
    assert 'src/base.ork:1:' in parity('', 1)
    math.write_text('inc(x: Int): Int -> missing')
    assert 'src/base.ork:1:' in run('check', code=2).stderr
    main.write_text('use "missing.ork"')
    assert 'E101' in run('build', code=2).stderr
    assert not (src / 'start').exists()
    main.write_text('when true {  \nout "  // }}  "  // keep\n}')
    run('fmt', '--check', code=1)
    run('fmt')
    assert main.read_text() == 'when true {\n    out "  // }}  "  // keep\n}\n'
    run('fmt', '--check')
    run('lint')
    run('test', code=2)
    tests = work / 'tests'
    tests.mkdir()
    (tests / 'ok_test.ork').write_text('stop 0')
    assert '1/1' in run('test').stdout
    (tests / 'bad_test.ork').write_text('stop 1')
    assert '1/2' in run('test', code=1).stdout
    main.write_text(r'''use string
use file
use time
use json
out json.quote(string.trim("  a\"b\\c\n🍎  "))
out file.exists("orku.toml")
out file.exists("no-such-file")
out time.nowMillis() > 0
out string.byteLen("🍎")
out string.byteAt("🍎", 0)
out string.byteAt("🍎", -1)
out string.byteAt("", 0)
''')
    parity('"a\\"b\\\\c\\u000a🍎"\ntrue\nfalse\ntrue\n4\n240\n-1\n-1\n')
    for call in ['string.trim(1)', 'time.nowMillis(1)', 'json.quote()', 'file.exists(false)']:
        main.write_text('use string\nuse time\nuse file\nuse json\nout '+call)
        assert 'E200' in run('check', code=2).stderr
    main.write_text('''copyText(x: String): String -> x
v := "halo"
2000 times {
    v = copyText(v)
}
out v''')
    parity('halo\n')
    parity('IDENT\nDECLARE\nIDENT\nPLUS\nINT\nEOF\n', entry=ROOT / 'examples/bootstrap/main.ork')
    print('Project, CLI, module diagnostics, builtins, frame reuse and lexer parity passed')
    parity('Draf\ntrue\n', entry=ROOT / 'examples/status.ork')
    for source, error in [
        ('enum A { X, X }', 'E102'),
        ('enum A { X }\nout A.Y', 'E101'),
        ('enum A { X }\nenum B { X }\nout A.X == B.X', 'E200'),
        ('enum A { X }\nout A.X + 1', 'E200'),
    ]:
        main.write_text(source)
        assert error in run('check', code=2).stderr
    print('Enum parity and validation passed')
