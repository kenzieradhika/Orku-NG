"""Linux smoke benchmark. Each sample is a separate process with OS page fault counters."""
import argparse
import os
from pathlib import Path
import statistics
import subprocess
import tempfile
import time


def sample(command, cwd):
    start = time.monotonic_ns()
    with tempfile.TemporaryFile() as out:
        with subprocess.Popen(command, cwd=cwd, stdout=out, stdin=subprocess.DEVNULL) as p:
            _, status, usage = os.wait4(p.pid, 0)
            p.returncode = os.waitstatus_to_exitcode(status)
            if p.returncode:
                raise subprocess.CalledProcessError(p.returncode, command)
        elapsed = (time.monotonic_ns() - start) / 1e6
        out.seek(0)
        return elapsed, usage.ru_minflt, out.read()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--compiler', default=Path(__file__).resolve().parents[1] / 'orku', type=Path)
    parser.add_argument('--runs', type=int, default=5)
    args = parser.parse_args()
    if args.runs < 1:
        parser.error('runs must be positive')
    compiler = args.compiler.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp)
        (path / 'sum.ork').write_text('total := 0\n1..10000 each i { total = total + i }\nout total\n')
        for phase, command in [('check', [compiler, 'check', 'sum.ork']),
                               ('build', [compiler, 'build', 'sum.ork']),
                               ('run', [compiler, 'run', 'sum.ork']),
                               ('ELF', [path / 'sum'])]:
            results = [sample(command, path) for _ in range(args.runs)]
            expected = b'50005000\n' if phase in ('run', 'ELF') else b''
            if any(data != expected for _, _, data in results):
                raise RuntimeError(f'unexpected output from {phase}')
            print(f'{phase:6} median {statistics.median(r[0] for r in results):.3f} ms, '
                  f'median minor faults {statistics.median(r[1] for r in results)}')


if __name__ == '__main__':
    main()
