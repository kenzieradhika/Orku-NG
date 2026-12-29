"""The original teaching frontend must run without its former C++ seed."""
from pathlib import Path
import subprocess
import tempfile
import json
from run import ROOT
from regression import frontend_cases as regression


def run(*args, status=0):
    p = subprocess.run(args, cwd=work, capture_output=True, timeout=12, env={'PATH':''})
    assert p.returncode == status, (args,p)
    return p.stdout.decode()


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    for tool in ['tokens','parse','check']:
        run(ROOT/'orku','build',ROOT/f'bootstrap/compiler/{tool}.ork','-o',tool)
    src = work/'input.ork'
    src.write_text('out 1+2\n')
    assert [json.loads(line) for line in run('./tokens').splitlines()] == ['out','1','+','2','\n']
    fields = run('./parse').splitlines()
    assert len(fields)==25 and fields[0]=='"root"' and fields[4]=='5' and fields[10]=='"binary"'
    assert run('./check')==''
    src.write_text('out 1 + true\n')
    assert run('./check',status=2).strip()=='E200'
    (work/'twice.ork').write_text('twice(x: Int): Int -> x * 2\n')
    src.write_text('use "twice.ork"\nout twice(9)\n')
    assert run('./check')==''
    assert run(ROOT/'orku','run',src)=='18\n'
    src.write_text('odd(x: Int): Bool -> { when x == 0 { give false }\ngive even(x-1) }\n'
                   'even(x: Int): Bool -> { when x == 0 { give true }\ngive odd(x-1) }\n'
                   'out odd(9)\n')
    assert run(ROOT/'orku','run',src)=='true\n'
    cases = json.loads((ROOT/'tests/Orku-cases-v0.1.json').read_bytes())['cases'] + regression
    for case in cases:
        src.write_bytes(case['source'].encode())
        diag = case['diagnostic'] or ''
        if diag.startswith('E'):
            assert run('./check',status=2).strip()==diag, case['id']
        else:
            run('./tokens')
            run('./parse')
            assert run('./check')=='',case['id']
print('Orku lexer, AST, type checker, local imports and mutual recursion passed')
