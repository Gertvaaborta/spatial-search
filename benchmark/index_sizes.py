"""Сравнение файлов индекса. Запуск из корня: python benchmark/index_sizes.py ./old ./prog"""
import csv
import subprocess
import sys
import tempfile
from pathlib import Path


def generate(nested, side):
    for i in range(side * side):
        if nested:
            r = 1001 + i
            x, y, d = -r, -r, 2 * r
        else:
            x, y, d = 30 * (i % side), 30 * (i // side), 20
        yield f"4 {x} {y} {x+d} {y} {x+d} {y+d} {x} {y+d}"


def build(exe, folder):
    name = folder / "data.idx"
    subprocess.run([exe, "index", "--input", folder / "p.txt", "--output", name],
                   check=True)
    return name.stat().st_size


if __name__ == "__main__":
    old, new = (Path(s).resolve() for s in sys.argv[1:])
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["case", "n", "bvh_bytes", "avl_bytes"])
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        for nested in (False, True):
            for side in (8, 16, 32, 64, 128):
                (folder / "p.txt").write_text("\n".join(generate(nested, side)))
                writer.writerow(["nested" if nested else "grid", side*side,
                                 build(old, folder), build(new, folder)])
