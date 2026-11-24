# Spec 054 plan, research R7: the AreaLight_EmitterMotion raytrace probes under the cell path. Usage: python3 -I predict_emittermotion.py specs/057-area-light-geometry/tools
import math, sys
T = sys.argv[1]
sys.path.insert(0, T)
import probe_expected as pe
import gen_scenes as gs

PROBES = [(6, 7), (5, 7), (7, 7)]
NS = 8          # pixel samples per axis
NL = 16         # light samples per shading
DY = gs.MOT_DY
cache = {}
def E(x, y, t):
    key = (round(x, 9), round(y, 9), round(t, 9))
    if key not in cache:
        quad = pe.Quad(*[[v[0], v[1] + DY * t, v[2]] for v in gs.EMITTER])
        cache[key] = pe.pixel_value("arealight", quad, [x, y, pe.RECEIVER_Z], pe.RECEIVER_N, pe.INTENSITY)
    return cache[key]

def hits(i, j):
    out = []
    for b in range(NS):          # row (y)
        for a in range(NS):      # column (x)
            sx = (a + 0.5) / NS
            sy = (b + 0.5) / NS
            x = -1.0 + (i + sx) * 0.25
            y = 1.0 - (j + sy) * 0.25
            t = (b * NS + a + 0.5) / (NS * NS)
            out.append((sx, sy, x, y, t))
    return out

def current(i, j):
    hs = hits(i, j)
    m = sum(E(x, y, t)[0] for (_, _, x, y, t) in hs) / len(hs)
    var = sum(E(x, y, t)[1] ** 2 / NL for (_, _, x, y, t) in hs) / len(hs) ** 2
    return m, math.sqrt(var)

def cell(i, j, K, scheme):
    hs = hits(i, j)
    x0 = -1.0 + i * 0.25; x1 = x0 + 0.25
    y0 = 1.0 - j * 0.25;  y1 = y0 - 0.25
    corners = [(x0, y0), (x1, y0), (x0, y1), (x1, y1)]
    if scheme == "trap":
        times = [k / K for k in range(K + 1)]
    else:
        times = [(k + 0.5) / K for k in range(K)]
    W = {}
    for (sx, sy, x, y, t) in hs:
        wc = [(1 - sx) * (1 - sy), sx * (1 - sy), (1 - sx) * sy, sx * sy]
        if scheme == "trap":
            k = min(int(t * K), K - 1); f = t * K - k
            lt = {k: 1 - f, k + 1: f}
        else:
            k = min(int(t * K), K - 1)
            lt = {k: 1.0}
        for c in range(4):
            for kk, l in lt.items():
                W[(c, kk)] = W.get((c, kk), 0.0) + wc[c] * l / len(hs)
    m = sum(w * E(corners[c][0], corners[c][1], times[k])[0] for (c, k), w in W.items())
    var = sum(w * w * E(corners[c][0], corners[c][1], times[k])[1] ** 2 / NL for (c, k), w in W.items())
    return m, math.sqrt(var)

for (i, j) in PROBES:
    e_avg, e0, sg = gs.motion_expected(i, j)
    tol = pe.tolerance(sg, NS * NS * NL)
    m, sd = current(i, j)
    print("pixel (%d,%d): expected %.6f tol %.6f | current raytrace: bias %+.6f sd %.6f margin %.1f sd" % (i, j, e_avg, tol, m - e_avg, sd, (tol - abs(m - e_avg)) / sd))
    for scheme in ("trap", "mid"):
        for K in (1, 2, 4, 8, 16, 32, 64):
            m, sd = cell(i, j, K, scheme)
            b = m - e_avg
            print("   %-4s K=%-2d shadings/cell=%-2d bias %+.6f (%.2f tol) sd %.6f margin %.1f sd" % (scheme, K, K + (1 if scheme == "trap" else 0), b, abs(b) / tol, sd, (tol - abs(b)) / sd))
