"""Проверка двух режимов через файлы. Нужен Python 3."""
import random
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parent.parent
prog = root / "prog.exe"
if not prog.exists():
    prog = root / "prog"
rng = random.Random(42)


def cross(a, b, p):
    return (b[0]-a[0])*(p[1]-a[1]) - (b[1]-a[1])*(p[0]-a[0])


def hull(points):
    def chain(seq):
        result = []
        for p in seq:
            while len(result) >= 2 and cross(result[-2], result[-1], p) <= 0:
                result.pop()
            result.append(p)
        return result[:-1]
    points = sorted(set(points))
    return chain(points) + chain(reversed(points))


# Эталон проверяет все стороны, без дерева и двоичного поиска.
def reference(polygons, points):
    def area(poly):
        return abs(sum(cross((0, 0), a, b) for a, b in zip(poly, poly[1:] + poly[:1])))
    order = sorted(range(len(polygons)), key=lambda i: area(polygons[i]))
    for p in points:
        for i in order:
            poly = polygons[i]
            signs = [cross(a, b, p) for a, b in zip(poly, poly[1:] + poly[:1])]
            if min(signs) >= 0 or max(signs) <= 0:
                yield i
                break
        else:
            yield -1


def check(name, polys, queries, expected):
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder / "p").write_text(polys)
        (folder / "q").write_text(queries)
        subprocess.run([prog, "index", "--input", "p", "--output", "idx"], cwd=tmp, check=True)
        subprocess.run([prog, "search", "--index", "idx", "--input", "q",
                        "--output", "ans"], cwd=tmp, check=True)
        actual = (folder / "ans").read_text().splitlines()
        expected = list(map(str, expected))
        assert len(actual) == len(expected), name
        for i, (a, b) in enumerate(zip(actual, expected)):
            if a != b:
                raise AssertionError((name, i, a, b))
        print(name, len(actual), "OK")


check("example", (root/"examples"/"polygons.txt").read_text(), (root/"examples"/"queries.txt").read_text(),
      (root/"examples"/"expected.txt").read_text().split())
check("empty", "", "1 1\n0 0", [-1, -1])
check("no queries", "3 0 0 0 1 1 0", "", [])
check("edges", "7 -2 -2 0 -2 2 -2 2 2 2 2 -2 2 -2 -2",
      "0 -2\n2 2\n-2 0\n0 0\n2.001 0\n-3 -2", [0, 0, 0, 0, -1, -1])
check("decimal", "3 0.1 0.1 0.1 0.9 0.9 0.1", "0.5 0.5\n0.6 0.6\n0.2 0.2", [0, -1, 0])


def compare(name, polys, points):
    def pairs(seq):
        return " ".join(f"{x} {y}" for x, y in seq)
    data = "\n".join(f"{len(poly)} {pairs(poly)}" for poly in polys)
    check(name, data, "\n".join(f"{x} {y}" for x, y in points), reference(polys, points))


nested = [[(-r, 0), (0, r), (r, 0), (0, -r)] for r in range(1, 101)]
rng.shuffle(nested)
compare("nested", nested, [(x, 0) for x in range(-101, 102)])
shapes = []
for i in range(36):
    x, y = 50*(i%6), 50*(i//6)
    poly = hull([(x+rng.randrange(45), y+rng.randrange(45)) for _ in range(24)])
    if i % 2:
        poly.reverse()
    shapes.append(poly)
points = [(rng.randrange(-5, 305), rng.randrange(-5, 305)) for _ in range(5000)]
compare("random", shapes, points + [p for poly in shapes for p in poly])

