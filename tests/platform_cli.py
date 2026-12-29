"""Run the actual cross-built CLI and programs on the target kernel."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from regression import cases as extra
from run import ROOT


cli = Path(sys.argv[1]).resolve()
target = sys.argv[2]
cases = json.loads((ROOT/'tests/Orku-cases-v0.1.json').read_text(encoding='utf-8'))['cases'] + extra


def invoke(*args, stdin='', status=0, diag='', output=b''):
    p = subprocess.run(args, cwd=folder, input=stdin.encode(), capture_output=True, timeout=30)
    assert (p.returncode, p.stdout, p.stderr[:4]) == (status, output, (diag or '').encode()), (args, p)


def sign(path):
    if target.startswith('macos'):
        subprocess.run(['codesign','--force','--sign','-',path],check=True)


for case in cases:
    with TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder/'main.ork').write_bytes(case['source'].encode())
        for key,data in case.get('files',{}).items():
            (folder/key).write_bytes(data.encode())
        expected = dict(status=case['status'],diag=case['diagnostic'],output=case['stdout'].encode())
        static = expected if (case['diagnostic'] or '').startswith('E') else {}
        invoke(cli,'check','main.ork',**static)
        invoke(cli,'run','main.ork',stdin=case['stdin'],**expected)
        dest = folder/('app.exe' if target=='windows-x64' else 'app')
        invoke(cli,'build','--target',target,'main.ork','-o',dest.name,**static)
        if static:
            assert not dest.exists()
        else:
            dest.chmod(0o700)
            sign(dest)
            invoke(dest,stdin=case['stdin'],**expected)
print(target,len(cases),'check, run and standalone cases passed')

with TemporaryDirectory() as tmp:
    folder = Path(tmp)
    invoke(cli,"check","--stdin","demo.ork",stdin="out 1\n")
    invoke(cli,'repl',stdin='dua(n: Int): Int -> n * 2\nnama := ["Ayu",\n"Rio"]\n:cancel\ntiga(n: Int): Int -> n * 3\nnama\ndua(tiga(4))\n:reset\ndua(n: Int): Int -> n + 1\ndua(3)',output=b'["Ayu", "Rio"]\n24\n4\n')
    invoke(cli,'repl',stdin='x := 7\nx * 9\n',output=b'63\n')
    for lib in ['http','web','sqlite','mysql','postgres']:
        invoke(cli,'check','--stdin','demo.ork',stdin='use '+lib,status=2,diag='E022')
    src = folder/'demo.ork'
    src.write_bytes(b'use file\nout file.create("data.txt", "a\\nb")\nout file.exists("data.txt")')
    invoke(cli,'run',src.name,output=b'true\ntrue\n')
    invoke(cli,'run',src.name,output=b'false\ntrue\n')
    assert (folder/'data.txt').read_bytes()==b'a\nb'
    invoke(cli,'build',src.name,status=2,diag='E022')
    src.write_bytes((ROOT/'examples/order.ork').read_bytes())
    for _ in range(2):
        invoke(cli,'build','--target','wasm',src.name)
    assert (folder/'demo.wasm').read_bytes() == (ROOT/'build/order.wasm').read_bytes()
    src.write_bytes(b'use json\nout 0.00000001\nout 123456789012345678901.0\nout valueOr(json.decode("1.25e2", 0.0), 0.0)\nout present(json.decode("1e9999", 0.0))')
    invoke(cli,'run',src.name,output=b'0.00000001\n123456789012345683968.0\n125.0\nfalse\n')
print('REPL, module guards, files, deterministic Wasm and JSON passed')
