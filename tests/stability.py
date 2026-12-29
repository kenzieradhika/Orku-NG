"""Linux memory baselines for the native CLI and its standalone output."""
from pathlib import Path
import resource
import sys
import subprocess
import tempfile
from run import ROOT
from arithmetic import verify


def sample(proc):
    root = Path('/proc') / str(proc.pid)
    fields = dict(line.split(':', 1) for line in (root/'status').read_text().splitlines())
    return [int(fields[key].split()[0]) for key in ('VmSize', 'VmRSS')] + [len(list((root/'fd').iterdir()))]


def session(cli, workload, expected):
    with subprocess.Popen([cli, 'repl'], stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        def batch(text, value):
            proc.stdin.write(text + b':vars\n')
            proc.stdin.flush()
            assert proc.stdout.readline() == f'x : Int = {value}\n'.encode()
            return sample(proc)
        before = batch(b'x := 7\n:cancel\n', 7)
        after = batch(workload, expected)
        proc.communicate(timeout=10)
        print(cli.name, 'REPL [VmSize KiB, RSS KiB, fd]', before, after)
        assert proc.returncode == 0
        assert after[0] <= before[0]+2048 and after[1] <= before[1]+2048
        assert after[2] == before[2]


def limit():
    resource.setrlimit(resource.RLIMIT_AS, (64 << 20, 64 << 20))


verify(Path(sys.argv[1]).resolve() if len(sys.argv) == 2 else ROOT/"orku")
if len(sys.argv) == 2:
    session(Path(sys.argv[1]).resolve(), b'x = x + 1\n' * 4096, 4103)
    sys.exit(0)


with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    (folder/'a').write_text('pertama')
    (folder/'b').write_text('b')
    src = folder/'main.ork'
    src.write_text('''use file
a := file.read("a") else { stop 2 }
128 times {
    b := file.read("b") else { stop 3 }
    when b != "b" { stop 4 }
}
out a
''')
    subprocess.run([ROOT/'orku','build','main.ork','-o','app'], cwd=tmp, check=True)
    p = subprocess.run(['./app'], cwd=tmp, preexec_fn=limit, capture_output=True, timeout=10)
    print('file.read under 64 MiB', p)
    src.write_text('x: ' + '['*300 + 'Int' + ']'*300 + ' := 1')
    depth = subprocess.run([ROOT/'orku','check','main.ork'], cwd=tmp, capture_output=True, timeout=5)
    print('type depth', depth.returncode, depth.stderr[:75])
    session(ROOT/'orku', b':cancel\n' * 2048, 7)
    assert depth.returncode == 2 and b'nesting limit' in depth.stderr
    assert p.returncode == 0 and p.stdout == b'pertama\n'

    src.write_text('''first := ask ""
1100 times {
    x := ask ""
    when x != "b" { stop 3 }
}
out first
''')
    subprocess.run([ROOT/'orku','build','main.ork','-o','app'], cwd=tmp, check=True)
    p = subprocess.run(['./app'], cwd=tmp, preexec_fn=limit, capture_output=True,
                       input=b'pertama\r\n'+b'b\n'*1099+b'b', timeout=10)
    print('ask under 64 MiB', p)
    assert p.returncode == 0 and p.stdout == b'pertama\n'

    # times exposes no index. An unused box per step exceeds 64 MiB here.
    src.write_text('3000000 times {}\nout 42\n')
    subprocess.run([ROOT/'orku','build','main.ork','-o','app'], cwd=tmp, check=True)
    p = subprocess.run(['./app'], cwd=tmp, preexec_fn=limit, capture_output=True, timeout=10)
    assert p.returncode == 0 and p.stdout == b'42\n', p
