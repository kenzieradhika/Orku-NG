"""Check integer lowering against an independent, deterministic oracle."""
from pathlib import Path
import random
import subprocess
import tempfile


def expression(rng, depth):
    if not depth:
        n = rng.randrange(1, 20)
        return str(n), n
    left, a = expression(rng, depth - 1)
    right, b = expression(rng, depth - 1)
    op = rng.choice('+-*/%' if b else '+-*')
    # Orku truncates division towards zero, including negative operands.
    q = (abs(a) // abs(b)) * (-1 if a*b < 0 else 1) if b else 0
    result = {'+': a+b, '-': a-b, '*': a*b, '/': q, '%': a-q*b}
    return f'({left} {op} {right})', result[op]


def verify(cli):
    rng = random.Random(20261230)
    cases = [expression(rng, 3) for _ in range(500)]
    for a in (0, 1, 7, 12345, 999999999, 1000000000):
        for b in (1, 2, 5, 7):
            cases.extend([(f'{a} + {b} * 3', a+b*3),
                          (f'{a} - {b} - 2', a-b-2),
                          (f'{a} / {b} % 7', a//b%7)])
    edges = 0
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp)/'main.ork'
        for i in range(0, len(cases), 30):
            group = cases[i:i+30]
            src.write_text(''.join('out '+expr+'\n' for expr, _ in group))
            got = subprocess.check_output([cli, 'run', src], timeout=10).splitlines()
            assert len(got) == len(group)
            for (expr, expected), actual in zip(group, got):
                assert str(expected).encode() == actual, (expr, expected, actual)
        for width in (8, 16, 32, 64):
            for signed in (False, True):
                tag = ('i' if signed else 'u') + str(width)
                lo = -2**(width-1) if signed else 0
                hi = 2**(width-int(signed))-1
                invalid = [(hi, '+ 1'), (lo, '- 1'), (hi, '* 2')]
                if signed:
                    invalid.append((lo, '/ -1'))
                for value, op in invalid:
                    src.write_text(f'x: {tag} := {value}\nout x {op}')
                    p = subprocess.run([cli, 'run', src], capture_output=True, timeout=10)
                    assert (p.returncode, p.stdout, p.stderr[:4]) == (1, b'', b'R302'), (tag, value, op, p)
                    edges += 1
    print(cli.name, len(cases), 'expressions and', edges, 'overflow checks passed')
