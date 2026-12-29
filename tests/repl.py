"""Exercise complete sessions through stdin, including recovery and I/O."""
import subprocess


def session(source, output, errors=(), status=0):
    p = subprocess.run(["./orku", "repl"], input=source, text=True,
                       capture_output=True, timeout=5)
    assert p.returncode == status, p
    assert p.stdout == output, p
    assert [line.split()[0] for line in p.stderr.splitlines()] == list(errors), p


session("x := 5\nx + 3\nx = x * 2\nx\n:vars\n", "8\n10\nx : Int = 10\n")
session("dua(a) -> a * 2\ndua(6)\nuse math\nmath.abs(-5)\n", "12\n5\n")
session("nilai := 3\n2 times {\n nilai = nilai + 1\n}\nnilai\n", "5\n")
session('out "sekali"\nn := ask "? "\nAyu\nn\n1 + 2\n', "sekali\n? Ayu\n3\n")
session('out "{{" // [\n' +
        '2 +\n3\n(4 +\n 5)\n', "{\n5\n9\n")
session("x := 7\nx = 1 / 0\nx\nx = true\nx\n", "7\n7\n", ["R301", "E200"])
session("x := 7\nwhen true {\n x = 9\n out 1 / 0\n}\nx\n", "7\n", ["R301"])
session("x := 1\nx := 2\nx\n:reset\nx\n", "1\n", ["E102", "E101"])
session("when true {\n:cancel\n4\n:quit\n5\n", "4\n")
session("when true {\n", "", ["E010"], 2)
session("stop 3\nout 0\n", "", status=3)
session('type Buku {\n nama String\n}\n[Buku {nama: "Orku"}]\n1..3\n',
        '[Buku {nama: "Orku"}]\n1..3\n')
session("x := [1,\n2]\nx[0] = 9\nx\n", "[9, 2]\n")
session("out )\n1 + 2\n", "3\n", ["E010"])
session('dua(n: Int): Int -> n * 2\nnama := ["Ayu",\n"Rio"]\n:cancel\ntiga(n: Int): Int -> n * 3\nnama\ndua(tiga(4))\n:reset\ndua(n: Int): Int -> n + 1\ndua(3)', '["Ayu", "Rio"]\n24\n4\n')
print("REPL sessions passed")
