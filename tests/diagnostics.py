from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / 'orku'
CASES = [
    ('unterminated-string', 'out "x', 'E001', 1, 5, 'out "x', 4, 'String belum ditutup'),
    ('unknown-name', 'out unknown', 'E101', 1, 5, 'out unknown', 4, 'Nama tidak dikenal'),
    ('type-mismatch', 'out 1 + true', 'E200', 1, 7, 'out 1 + true', 6, 'Int dan Bool tidak cocok'),
]

with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / 'main.ork'
    passed = 0
    for name, code, diagnostic, line, col, excerpt, caret_col, summary in CASES:
        source.write_text(code, encoding='utf-8')
        result = subprocess.run([CLI, 'check', str(source)], capture_output=True, text=True)
        location = re.search(rf'{diagnostic}  .*main\.ork:{line}:{col}  ', result.stderr)
        excerpt_and_caret = f'{excerpt}\n{" " * caret_col}^\n'
        if result.returncode == 2 and location and excerpt_and_caret in result.stderr and summary.casefold() in result.stderr.casefold() and 'Orku Core' not in result.stderr:
            passed += 1
        else:
            print(f'{name}: status={result.returncode}, stderr={result.stderr!r}')

print(f'{passed}/{len(CASES)} diagnostic cases passed')
raise SystemExit(passed != len(CASES))
