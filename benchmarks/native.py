"""Compare native output and wall time for one or more Orku compilers."""
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

source = Path(__file__).with_name("calls.ork")
with tempfile.TemporaryDirectory() as tmp:
    target = Path(tmp) / "calls"
    for compiler in sys.argv[1:] or ["./orku"]:
        subprocess.run([compiler, "build", source, "-o", target], check=True)
        times = []
        for i in range(11):
            start = time.perf_counter_ns()
            result = subprocess.check_output([target], timeout=10)
            elapsed = time.perf_counter_ns() - start
            assert result == b"10000\n", result
            if i:
                times.append(elapsed / 1e6)
        print(f"{compiler}: 10000 calls, median {statistics.median(times):.3f} ms (10 runs)")
