"""Orku developer command regressions, including no-effect checks."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run

root = Path(__file__).resolve().parents[1]
cli = root / 'orku'


def call(*args, status=0, data=''):
    p = run([cli, *args], cwd=work, input=data, capture_output=True, timeout=10, text=True)
    assert p.returncode == status, (args, p)
    return p


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    main = work / 'main.ork'
    main.write_bytes(b'// text\r\nx:=1\r\nwhen x>0{\r\nout "http://a   b" // }\r\n}\r\n')
    expected = '// text\nx := 1\nwhen x > 0 {\n    out "http://a   b" // }\n}\n'
    original = main.read_bytes()
    assert call('fmt', main).stdout == expected
    call('fmt', '--check', main, status=1)
    assert main.read_bytes() == original
    main.chmod(0o640)
    call('fmt', '--write', main)
    assert main.read_text() == expected and main.stat().st_mode & 0o777 == 0o640
    call('fmt', '--check', main)
    (work / 'symlink.ork').symlink_to(main)
    call('fmt', '--write', 'symlink.ork', status=2)
    main.write_text('out "oops')
    call('fmt', '--write', main, status=2)
    assert main.read_text() == 'out "oops'
    for path in [*root.glob('examples/**/*.ork'), root / 'tools/source_stats.ork']:
        formatted = call('fmt', path).stdout
        assert call('fmt', '-', data=formatted).stdout == formatted
        call('check', '--stdin', path, data=formatted)
    main.write_text('''use file
/// Hitung harga
harga(n: Int): Int -> n * 2
out file.create("side-effect", "bad")
''')
    assert 'Hitung harga' in call('doc', main).stdout
    assert 'harga(n: Int): Int' in call('doc', main).stdout
    call('lint', main)
    call('check', '--stdin', main, status=2, data='out missing')
    assert not (work / 'side-effect').exists()
    main.write_text('x := 3\nx = x\nwhen true { out x }\nstop 0\nout 8')
    messages = call('lint', main, status=1).stderr
    assert all(code in messages for code in ['W101', 'W102', 'W103'])
    call('test', '.', status=2)
    tests = work / 'tests'
    tests.mkdir()
    (tests / 'b_test.ork').write_text('out "second"')
    (tests / 'a_test.ork').write_text('stop 5')
    p = call('test', status=1)
    assert '1/2 lulus' in p.stdout and p.stdout.index('a_test.ork') < p.stdout.index('second')
    (tests / 'a_test.ork').write_text('out "first"')
    assert '2/2 lulus' in call('test').stdout
    main.write_text('harga := 7\nharga = harga + 1\nout harga')
    debug = call('debug', main, data='b 3\nc\np harga\nc\n')
    assert 'harga : Int = 8' in debug.stderr and debug.stdout == '8\n'
    assert call('debug', main, data='q\n').stdout == ''
    assert 'run x3 (ms)' in call('bench', main, '--runs', '3').stdout
    call('bench', main, '--runs', '0', status=2)
    main.write_text('stop 1')
    call('bench', main, status=1)
print('Formatter, lint, docs, test discovery, debug, bench and stdin checks passed')

with TemporaryDirectory() as tmp:
    work = Path(tmp)
    repo = work / 'catalog'
    repo.mkdir()
    src = work / 'kasir.ork'
    src.write_text('jumlah(x: Int) -> x + 1')
    flags = ('--registry', repo)
    call('pack', src, '1.0.0', *flags)
    src.write_text('jumlah(x: Int) -> x + 2')
    call('pack', src, '1.0.0', *flags, status=2)
    call('pack', src, '1.1.0', *flags)
    call('pack', src, '1.2.3/../x', *flags, status=2)
    assert call('list', *flags).stdout == 'kasir@1.0.0\nkasir@1.1.0\n'
    call('init')
    call('add', '../kasir@1.0.0', *flags, status=2)
    call('add', 'kasir@1.2.0', *flags, status=2)
    call('add', 'kasir@1.0.0', *flags)
    call('install')
    (repo / 'kasir@1.0.0.ork').unlink()
    (work / 'main.ork').write_text('use kasir\nout jumlah(10)')
    assert call('run', 'main.ork').stdout == '11\n'
    src.write_text('out "side effect"')
    call('pack', src, '2.0.0', *flags, status=2)
    assert not (repo / 'kasir@2.0.0.ork').exists()
print('Versioned local catalog and lock snapshot passed')
