"""Alpha 5 checks in interpreter, standalone ELF and REPL."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

ROOT = Path(__file__).resolve().parents[1]
CLI = ROOT / "orku"


def command(*args, status=0, source=""):
    p = subprocess.run(args, cwd=work, text=True, input=source, capture_output=True, timeout=8)
    assert p.returncode == status, (args, p)
    return p


def matches(source, expected):
    (work / "program.ork").write_text(source)
    command(CLI, "check", "program.ork")
    command(CLI, "build", "program.ork")
    for p in [command(CLI, "run", "program.ork"), command("./program")]:
        assert (p.stdout, p.stderr) == (expected, ""), p


def rejects(source, code):
    (work / "bad.ork").write_text(source)
    for cmd in ["check", "run", "build"]:
        p = command(CLI, cmd, "bad.ork", status=2)
        assert p.stderr.startswith(code + " ") and not p.stdout, p
        assert not (work / "bad").exists()


with TemporaryDirectory() as tmp:
    work = Path(tmp)
    matches("""xs := [[1], [2]]
ys := xs + xs
ys[0][0] = 9
out xs[0][0]
out ys[0][0]
out ys[2][0]
empty: [[Int]] := []
ys = empty + ys + []
out len(ys)
""", "1\n9\n1\n4\n")
    rejects("x := [1] + [true]", "E200")
    matches((ROOT / "examples/order.ork").read_text(), "Buku\nSudah dibayar\n20000\n17500\n")
    matches("""enum A { Satu, Dua }
s := A.Dua
out s
out s != A.Satu
out "{s}"
check s {
    A.Satu => out "satu"
    _ => out "lain"
}
""", "A.Dua\ntrue\nA.Dua\nlain\n")
    matches("""struct Buku { id Int }
salin[T](v: T): T -> v
ambil[T](a: Option[T], cadangan: T): T -> valueOr(a, cadangan)
b := salin(Buku {id: 42})
x: Option[Buku] := none()
out present(x)
x = some(b)
b.id = 1
out ambil(x, b).id
out present(x)
out salin("ok")
out salin(7)
""", "false\n42\ntrue\nok\n7\n")
    matches("""opsi: Option[[Int]] := some([3,4])
out valueOr(opsi, [0])[1]
opsi = none()
out valueOr(opsi, [5])[0]
angka: Option[u8] := some(255)
out valueOr(angka, 0)
""", "4\n5\n255\n")
    matches("""enum X { A, B }
tunjuk(x: X) -> x
out X.B.tunjuk()
out tunjuk(X.A) == X.A
""", "X.B\ntrue\n")
    matches("""pilih[T](v: T): T -> {
    salinan: T := v
    give salinan
}
abaikan(x: Int, y: Int, z: Int): Int -> z
nol(): Int -> 0
out abaikan(1 + 2, 3 * 4, pilih(42) + nol())
out pilih("teks")
""", "42\nteks\n")
    matches("when false { out 1 / 0 }\nout 2 + 3 * 4", "14\n")
    assert command(CLI, "ir", "program.ork").stdout.splitlines()[0].endswith("slots=1")
    rejects("enum A { X, Y }\ncheck A.X { A.X => out 1 }", "E203")
    rejects("enum A { X, X }", "E102")
    rejects("enum A { X }\nout A.Y", "E101")
    rejects("enum A { X }\nenum B { X }\nout A.X == B.X", "E200")
    rejects("enum A { X }\ncheck A.X {\nA.X => out 1\nA.X => out 2\n}", "E102")
    rejects("enum A { X }\na := A.X\nout a.X", "E200")
    rejects("x := none()", "E200")
    rejects("x: Option[Int] := some(true)", "E200")
    rejects("out valueOr(some(1), false)", "E200")
    rejects("out present([1])", "E200")
    rejects("sama[T](a: T, b: T): T -> a\nout sama(1, true)", "E200")
    rejects("id[T](x: T): T -> true\nout id(1)", "E200")
    rejects("struct A { x Int }\nf(a: A) -> a.x\nout true.f()", "E200")
    rejects("salah[T](a: Int): Int -> a", "E202")
    p = command(CLI, "repl", source="""enum Lampu { On, Off }
mode: Option[Lampu] := none()
mode
mode = some(Lampu.On)
mode
mode = some(1)
valueOr(mode, Lampu.Off)
""")
    assert p.stdout == "none()\nsome(Lampu.On)\nLampu.On\n" and p.stderr.startswith("E200"), p
print("Core type tests passed in interpreter, standalone ELF and REPL")
