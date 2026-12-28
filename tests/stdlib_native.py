"""Compare every stdlib regression in separate, empty working directories."""
from native import compare
from stdlib import cases

passed = sum(compare(case) for case in cases)
print(f"Stdlib ELF parity: {passed} executable, {len(cases)-passed} rejected")
