"""Looks for the causes of cracks between polygons in a frame dumped by the wrapper (BLW_DUMP_FRAME=n).

    python tools/crack_check.py [game/dump_frame.txt]

For all triangles it counts:
  - shared edges whose vertices match exactly (watertight),
  - T-junctions: a vertex lying inside another triangle's edge (not on its ends),
  - near misses: two vertices closer than 0.5 pixel but not identical.
"""
import math
import sys
from collections import defaultdict
from pathlib import Path


def load(path):
    draws, cur = [], None
    for line in Path(path).read_text().splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "draw":
            prim, tex, blend, nv, ni = map(int, parts[1:6])
            cur = {"prim": prim, "tex": tex, "blend": blend, "v": [], "i": [], "ni": ni}
            draws.append(cur)
        elif parts[0] == "v":
            cur["v"].append(tuple(map(float, parts[1:3])))
        else:
            cur["i"] += map(int, parts)
    return draws


def triangles(d):
    idx = d["i"] if d["ni"] else list(range(len(d["v"])))
    v = d["v"]
    if d["prim"] == 4:  # list
        return [(v[idx[k]], v[idx[k + 1]], v[idx[k + 2]]) for k in range(0, len(idx) - 2, 3)]
    if d["prim"] == 5:  # strip
        return [(v[idx[k]], v[idx[k + 1]], v[idx[k + 2]]) for k in range(len(idx) - 2)]
    if d["prim"] == 6:  # fan
        return [(v[idx[0]], v[idx[k]], v[idx[k + 1]]) for k in range(1, len(idx) - 1)]
    return []


def main():
    draws = load(sys.argv[1] if len(sys.argv) > 1 else "game/dump_frame.txt")
    # the game keeps alpha blending on for everything (BOTHSRCALPHA): every triangle counts
    tris = [t for d in draws for t in triangles(d)]
    tris = [t for t in tris if abs((t[1][0] - t[0][0]) * (t[2][1] - t[0][1]) - (t[2][0] - t[0][0]) * (t[1][1] - t[0][1])) > 1e-3]
    print(f"{len(draws)} draws, {len(tris)} non-degenerate triangles")

    edges = defaultdict(int)
    verts = set()
    for t in tris:
        for a, b in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0])):
            edges[(min(a, b), max(a, b))] += 1
        verts.update(t)
    shared = sum(1 for n in edges.values() if n >= 2)
    print(f"{len(edges)} edges, {shared} shared exactly by two or more triangles, {len(verts)} distinct vertices")

    # spatial grid for vertices
    cell = 8.0
    grid = defaultdict(list)
    for p in verts:
        grid[(int(p[0] // cell), int(p[1] // cell))].append(p)

    near = 0
    examples = []
    for p in verts:
        gx, gy = int(p[0] // cell), int(p[1] // cell)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for q in grid[(gx + dx, gy + dy)]:
                    if q > p and math.dist(p, q) < 0.5:
                        near += 1
                        if len(examples) < 5:
                            examples.append((p, q))
    print(f"near misses (< 0.5 px apart, not equal): {near}", examples[:3])

    tj = 0
    tj_examples = []
    unshared = [e for e, n in edges.items() if n == 1]
    for a, b in unshared:
        length = math.dist(a, b)
        if length < 1:
            continue
        x0, x1 = sorted((a[0], b[0]))
        y0, y1 = sorted((a[1], b[1]))
        for gx in range(int(x0 // cell), int(x1 // cell) + 1):
            for gy in range(int(y0 // cell), int(y1 // cell) + 1):
                for p in grid[(gx, gy)]:
                    if p in (a, b):
                        continue
                    t = ((p[0] - a[0]) * (b[0] - a[0]) + (p[1] - a[1]) * (b[1] - a[1])) / (length * length)
                    if not 0.01 < t < 0.99:
                        continue
                    dist = abs((b[0] - a[0]) * (a[1] - p[1]) - (a[0] - p[0]) * (b[1] - a[1])) / length
                    if dist < 0.25:
                        tj += 1
                        if len(tj_examples) < 3:
                            tj_examples.append((a, b, p, round(dist, 4)))
    print(f"T-junctions (vertex within 0.25 px of an unshared edge's inside): {tj}")
    for e in tj_examples:
        print("  edge", e[0], e[1], "vertex", e[2], "off by", e[3])


if __name__ == "__main__":
    main()
