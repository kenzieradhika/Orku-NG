"""PR 20/21 diagnostics share a contract across the native and WASI CLIs."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CASES = [
    ("3 times", "E010", 1, 8, "Blok iterasi belum lengkap"),
    ('out 1 +', 'E010', 1, 8, 'Ekspresi belum lengkap'),
    ('out (1', 'E010', 1, 7, 'Kurung belum ditutup'),
    ('when true {', 'E010', 1, 12, 'Blok belum ditutup'),
    ('out [1', 'E010', 1, 7, 'List belum ditutup'),
    ('out [1][0', 'E010', 1, 10, 'Indeks belum ditutup'),
    ('out ask', 'E010', 1, 8, 'Prompt ask belum lengkap'),
    ('out ask true', 'E200', 1, 9, 'Prompt ask harus literal String'),
    ('out [1][true]', 'E200', 1, 9, 'Indeks harus Int'),
    ('out false and 1', 'E200', 1, 11, 'Tipe tidak cocok. Bool dan Int tidak cocok'),
    ('x: u8 := 256', 'E201', 1, 10, 'Literal di luar rentang'),
    ('out 9223372036854776s', 'E201', 1, 5, 'Literal di luar rentang'),
    ('out 9223372036854775808', 'E201', 1, 5, 'Literal di luar rentang'),
    ('out "x', 'E001', 1, 5, 'Teks string belum ditutup'),
    ('out unknown', 'E101', 1, 5, 'Nama tidak dikenal unknown'),
    ('out 1 + true', 'E200', 1, 7, 'Tipe tidak cocok. Int dan Bool tidak cocok'),
    ('out 1 + (2 * true)', 'E200', 1, 12, 'Tipe tidak cocok. Int dan Bool tidak cocok'),
    ('out 1\n\tout "é" + true', 'E200', 2, 10, 'Tipe tidak cocok. String dan Bool tidak cocok'),
    ('out 0\r\nout "x\\', 'E001', 2, 5, 'Teks string belum ditutup'),
]


def verify(invoke, folder):
    for source, code, line, col, message in CASES:
        (folder/'main.ork').write_bytes(source.encode())
        excerpt = source.splitlines()[line-1]
        caret = ''.join('\t' if c == '\t' else ' ' for c in excerpt[:col-1]) + '^'
        expected = f'{code}  main.ork:{line}:{col}  {message}\n{excerpt}\n{caret}\n'
        for args in [['check','main.ork'], ['build','--target','wasm','main.ork']]:
            result = invoke(args)
            assert result == (2,b'',expected.encode()), (source,args,result,expected)
            assert not (folder/'main.wasm').exists()


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)

        def invoke(args):
            proc = subprocess.run([ROOT/'orku',*args],cwd=folder,env={'PATH':''},
                                  capture_output=True,timeout=10)
            return proc.returncode,proc.stdout,proc.stderr

        verify(invoke,folder)
    print(len(CASES),'diagnostics passed in check and Wasm build')
