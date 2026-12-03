# Draws game/dump_frame.txt (see BLW_DUMP_FRAME) as flat triangles, one colour per texture, with a z-buffer.
# Usage: python tools/render_dump.py game/dump_frame.txt out.png
import sys, random
from PIL import Image
W, H, S = 640, 480, 1
img = Image.new("RGB", (W, H), (0, 0, 0)); px = img.load()
zb = [[2.0] * W for _ in range(H)]
cols = {}
def col(t):
    if t not in cols:
        r = random.Random(int(t) * 7919); cols[t] = (r.randrange(40, 256), r.randrange(40, 256), r.randrange(40, 256))
    return cols[t]
def tri(a, b, c, colr):
    xs = [a[0], b[0], c[0]]; ys = [a[1], b[1], c[1]]
    x0, x1 = max(int(min(xs)), 0), min(int(max(xs)) + 1, W); y0, y1 = max(int(min(ys)), 0), min(int(max(ys)) + 1, H)
    den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
    if den == 0: return
    for y in range(y0, y1):
        for x in range(x0, x1):
            l1 = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / den
            l2 = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / den
            l3 = 1 - l1 - l2
            if l1 < 0 or l2 < 0 or l3 < 0: continue
            z = l1 * a[2] + l2 * b[2] + l3 * c[2]
            if 0 <= z <= 1 and z <= zb[y][x]:
                zb[y][x] = z; px[x, y] = colr
tex = None; v = []
for line in open(sys.argv[1]):
    p = line.split()
    if not p: continue
    if p[0] == "draw": tex = p[2]; v = []
    elif p[0] == "v": v.append(tuple(map(float, p[1:4])))
    else:
        idx = list(map(int, p))
        for i in range(0, len(idx) - 2, 3): tri(v[idx[i]], v[idx[i + 1]], v[idx[i + 2]], col(tex))
img.save(sys.argv[2])
print({t: c for t, c in cols.items()})
