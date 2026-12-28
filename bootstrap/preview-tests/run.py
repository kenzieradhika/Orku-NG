"""Exercise the CLI as a black box in a fresh directory per case."""
import json
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def test(case, mode):
    with tempfile.TemporaryDirectory() as tmp:
        Path(tmp, 'main.ork').write_text(case['source'], encoding='utf-8')
        for name, content in case.get('files', {}).items():
            assert Path(name).name == name
            Path(tmp, name).write_text(content, encoding='utf-8')
        extra = case.get('args', []) if mode == 'run' else []
        p = subprocess.run([ROOT / 'orku', mode, 'main.ork', *extra], cwd=tmp,
                           input=case['stdin'].encode(), capture_output=True, timeout=5)
    diag = case['diagnostic']
    expected = (case['status'], case['stdout'].encode(), diag)
    if mode == 'check' and not (diag or '').startswith('E'):
        expected = (0, b'', None)
    match = re.match(rb'([ER]\d{3})  main\.ork:\d+:\d+ ', p.stderr)
    actual = (p.returncode, p.stdout, match[1].decode() if match else p.stderr or None)
    if actual != expected:
        print(case['id'], mode, actual, 'expected', expected, p.stderr[:300])
        return False
    return True


if __name__ == '__main__':
    cases = json.loads((ROOT / 'tests/Orku-cases-v0.1.json').read_text(encoding='utf-8'))['cases']
    results = [test(c, m) for c in cases for m in ('check', 'run')]
    print(f'{sum(results)}/{len(results)} checks passed ({len(cases)} programs)')
    raise SystemExit(not all(results))
