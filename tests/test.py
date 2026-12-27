"""Проверка двух режимов через файлы. Нужен Python 3."""
import random
import subprocess
import tempfile
from decimal import Decimal, getcontext
from pathlib import Path

root = Path(__file__).resolve().parent.parent
prog = root / "prog.exe"
if not prog.exists():
    prog = root / "prog"
rng = random.Random(42)
total = 0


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
    global total
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        (folder / "p").write_text(polys)
        (folder / "q").write_text(queries)
        subprocess.run([prog, "index", "--input", "p", "--output", "idx"], cwd=tmp, check=True)
        subprocess.run([prog, "search", "--index", "idx", "--input", "q",
                        "--output", "ans"], cwd=tmp, check=True)
        actual = (folder / "ans").read_text().splitlines()
        expected = list(map(str, expected))
        if len(actual) != len(expected):
            raise AssertionError((name, len(actual), len(expected)))
        for i, (a, b) in enumerate(zip(actual, expected)):
            if a != b:
                raise AssertionError((name, i, a, b))
        total += len(actual)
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


def square(r):
    return [(-r, -r), (r, -r), (r, r), (-r, r)]


# У двух квадратов совпадают центры, но между границами есть узкий зазор.
getcontext().prec = 100
eps = Decimal('1e-30')
compare("tiny gap", [square(1 + eps), square(1)],
        [(0, 0), (1, 0), (1+eps/2, 0), (1+eps, 0), (1+2*eps, 0),
         (0, -1-eps/2), (1+eps, 1+eps)])
check("precision beyond index", "3 0 0 2 0 0 2",
      "1 1\n1 1.000000000000000000000000000001\n1 0.999999999999999999999999999999",
      [0, -1, 0])
check("scientific notation", "4 -1e-40 0 1e-40 0 1e-40 2 -1e-40 2",
      "+.1e-39 1.\n-1.1e-40 1\n0 0", [0, -1, 0])

# Общая абсцисса у нескольких вертикальных сторон, у вершин и у запросов.
parallel = [[(0,y), (4,y), (4,y+2), (0,y+2)] for y in range(0,100,4)]
parallel += [[(4,101), (7,104), (4,107)], [(1,109), (4,110), (1,111)]]
compare("same x", parallel, [(x,y) for y in range(-1,113) for x in (0,1,3,4,5,7)])

# Длинная фигура проходит через множество столбцов, ещё одна далеко справа.
far = 10**50
wide = [[(-300,0), (500,0), (500,5), (-300,5)]]
wide += [[(x,10), (x+1,11), (x,12)] for x in range(0,60,2)]
wide += [[(far,0), (far+4,0), (far+4,4), (far,4)]]
compare("crossing and outlier", wide, [(x,3) for x in range(-305,506)] +
        [(far+i,2) for i in range(-1,6)])

# В одной из ветвей родителя вершина имеет тот же X, что и начало дочерней фигуры.
mixed = [[(-5,-1), (-1,-4), (2,1), (-1,4)],
         [(-10,0), (-5,-9), (6,-9), (10,0), (6,9), (-5,9)],
         [(-2,0), (-1,-1), (0,0), (-1,1)],
         [(3,-2), (5,-2), (5,2), (3,2)]]
compare("parents and slopes", mixed,
        [(x/2,y/2) for x in range(-21,22) for y in range(-20,21)])

# Проверяем разные версии в случайном порядке, в том числе после удаления рёбер.
clouds = []
for j in range(8):
    for i in range(8):
        x, y = 100*i, 100*j
        shape = hull([(x+rng.randrange(90), y+rng.randrange(90)) for _ in range(50)])
        clouds.append(shape if i % 2 else shape[::-1])
rng.shuffle(clouds)
queries = [(rng.randrange(800), rng.randrange(800)) for _ in range(3000)]
queries.extend(p for shape in clouds for p in shape)
rng.shuffle(queries)
compare("old versions", clouds, queries)

# Вложенные косые многоугольники. При переходе через вершины
# меняются сразу несколько активных рёбер на разных уровнях.
base = [(-6,-2), (-2,-5), (3,-4), (7,1), (2,6), (-4,4)]
layers = [[(r*x, r*y) for x,y in base] for r in range(1,51)]
rng.shuffle(layers)
samples = [(rng.randrange(-360,361), rng.randrange(-360,361)) for _ in range(2000)]
for layer in layers:
    for a,b in zip(layer, layer[1:]+layer[:1]):
        samples.append(a)
        samples.append(((a[0]+b[0])/2, (a[1]+b[1])/2))
compare("nested slopes", layers, samples)

# Для концентрических квадратов номер известен по расстоянию до центра.
radii = list(range(1, 10001))
rng.shuffle(radii)
ids = {r: i for i, r in enumerate(radii)}
rows = ["4 " + " ".join(f"{x} {y}" for x,y in square(r)) for r in radii]
xs = list(range(10002))
rng.shuffle(xs)
check("10000 squares", "\n".join(rows), "\n".join(f"{x} 0" for x in xs),
      [ids.get(max(1, x), -1) for x in xs])
print("Total:", total)

