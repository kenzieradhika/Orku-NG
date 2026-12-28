"""Build a second and third seed compiler and compare generated translations."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    seed = root / 'bootstrap' / 'seed.ork'
    src = work / 'input.ork'
    src.write_bytes(seed.read_bytes())

    def run(*args):
        return subprocess.run(args, cwd=work, check=True, stdout=subprocess.PIPE, timeout=30).stdout

    def compile_cpp(data, name):
        cpp = work / (name + '.cpp')
        cpp.write_bytes(data)
        run(os.environ.get('CXX', 'g++'), '-std=c++20', '-I', root / 'bootstrap', cpp, '-o', name)

    run(root / 'orku', 'build', seed, '-o', 'stage0')
    first = run('./stage0')
    compile_cpp(first, 'stage1')
    second = run('./stage1')
    assert first == second
    compile_cpp(second, 'stage2')
    assert run('./stage2') == first
    src.write_text('use string\nx := 3\nloop {\n    when x == 0 {\n        break\n    }\n    out x * 7\n    x = x - 1\n}\nout string.at("a🙂", 1)\n')
    compile_cpp(run('./stage2'), 'demo')
    assert run('./demo') == run(root / 'orku', 'run', src) == '21\n14\n7\n🙂\n'.encode()
print('Seed stage 0/1/2 fixed point and example passed')
