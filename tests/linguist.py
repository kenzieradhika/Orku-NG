"""Check editor metadata and exercise the Orku source utility in both backends."""
import json
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
editor = root / "editors/vscode"
manifest = json.loads((editor / "package.json").read_text())["contributes"]
entry = manifest["grammars"][0]
grammar = json.loads((editor / entry["path"]).read_text())
assert grammar["scopeName"] == entry["scopeName"] == "source.orku"
assert grammar["fileTypes"] == ["ork"]
assert manifest["languages"][0]["extensions"] == [".ork"]


def patterns(items):
    for rule in items:
        for key in ("match", "begin", "end"):
            if key in rule:
                re.compile(rule[key])
        yield rule
        yield from patterns(rule.get("patterns", []))


rules = {item["name"]: item for item in patterns(grammar["patterns"])}
for category, token in [("keyword.operator", "|>"), ("keyword.operator", ":="),
                        ("variable.other.interpolated", "{stats.code}"),
                        ("constant.character.escape", r"\n"), ("constant.numeric", "25ms")]:
    assert re.fullmatch(rules[category + ".orku"]["match"], token)

cli = root / "orku"
source = root / "tools/source_stats.ork"
with tempfile.TemporaryDirectory() as name:
    cwd = Path(name)
    exe = cwd / "stats"
    subprocess.run([cli, "build", source, "-o", exe], cwd=cwd, check=True, timeout=10)
    for data, result in [("", (0, 0, 0)), ("  ", (0, 0, 1)),
                         ('\t// komentar\r\n\r\nout "🌊" // inline\nout 2', (2, 1, 1)),
                         ('out "//"\n', (1, 0, 0))]:
        (cwd / "input.ork").write_bytes(data.encode())
        code, comments, blank = result
        expected = f"File .ork? Kode {code}, komentar {comments}, kosong {blank}\n"
        for cmd in ([cli, "run", source], [exe]):
            p = subprocess.run(cmd, input="input.ork\n", text=True, cwd=cwd,
                               capture_output=True, check=True, timeout=10)
            assert p.stdout == expected and not p.stderr, p
print("Orku grammar metadata, regex smoke checks and source stats parity passed")
