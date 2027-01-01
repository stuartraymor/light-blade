"""Where every building stands: metres in each town's own frame, X forward from the arrival point, Y to the right.
Yaw 0 faces +Y. The game code and the preview both read this. Old fronts and doors keep their places for the townspeople."""
import math
FACE_WEST = 90                                                            # toward the arriving traveller
PLANS, PAVE = {}, {}

def add(town, model, x, y, yaw=0, size=1.): PLANS.setdefault(town, []).append((model, round(x, 2), round(y, 2), round(yaw, 1), size))
def rows(town, houses, gap, n, x0=-6., step=12., skip=(), size=1.):
    for i in range(n):
        for s in (-1, 1):
            if (i, s) not in skip: add(town, houses[(i * 2 + (s > 0) * 3) % len(houses)], x0 + i * step, s * (gap - 3.9), 180 if s > 0 else 0, size)
def wall(town, model, points, tower=None, ends=True, unit=12.):
    """Pieces along a line; the outside lies to the right of the walk (toward +Y when walking +X)."""
    for i, (p, q) in enumerate(zip(points, points[1:])):
        L = math.dist(p, q); n = max(1, round(L / unit)); a = math.degrees(math.atan2(q[1] - p[1], q[0] - p[0]))
        for j in range(n): add(town, model, p[0] + (q[0] - p[0]) * j / n, p[1] + (q[1] - p[1]) * j / n, a, (round(L / n / unit, 4), 1., 1.))
        if tower and (ends or i): add(town, tower, *p, a)
    if tower and ends: add(town, tower, *points[-1], a)
def pave(town, x0, x1, y0, y1): PAVE.setdefault(town, []).append((x0, x1, y0, y1))

# Rivers Bend: the walled river city. Market street, a palace square with the cathedral, back streets, curtain walls.
N = "Rivers Bend"; R = ["river_a", "river_b", "river_c", "river_d", "river_e"]
rows(N, R, 17, 6, skip={(1, -1)}); add(N, "river_palace", 96, 0, FACE_WEST); add(N, "river_cathedral", 78, -20, 0); add(N, "alder_fountain", 78, 0, 0, 1.25)
for i, (m, x) in enumerate((("river_c", 72.5), ("river_e", 83.6))): add(N, m, x, 21, 180)
for i in range(6): add(N, R[(i * 3 + 1) % 5], -6 + i * 12, -33.5, 180); add(N, R[(i * 2 + 4) % 5], -6 + i * 12, 33.5, 0)
for i in range(4): add(N, R[(i + 2) % 5], -18, -41.2 + i * 10.2 if i < 2 else 24 + (i - 2) * 10.6, -90)
add(N, "river_gate", -32, 0, FACE_WEST); W = [(-32, 11.5), (-32, 52), (118, 52), (118, -56), (-32, -56), (-32, -11.5)]
for y, a in ((52, 0), (-56, 180)): add(N, "river_gate", 63, y - (.9 if y > 0 else -.9), a)
for y, s in ((52, 1), (-56, -1)): [wall(N, "river_wall", q[::s]) for q in ([(-28.8, y), (53, y)], [(73, y), (114.8, y)])]; [add(N, "river_tower", x, y, 0) for x in (-32, 118)]
wall(N, "river_wall", W[2:4]); wall(N, "river_wall", [(-32, -52.8), (-32, -9.2)]); wall(N, "river_wall", [(-32, 9.2), (-32, 48.8)])
[add(N, "river_tower", x, y, 0) for y in (52, -56) for x in (-5, 24)] + [add(N, "river_tower", 94, 52, 0)]; [add(N, "river_tower", x, y, 0) for x, y in ((118, -20), (118, 16), (-32, 30), (-32, -34))]
pave(N, 66, 94, -18, 18); pave(N, -28, -8, -6, 6)

# Ironridge: basalt streets below the black keep, the domed observatory in the forecourt.
N = "Ironridge"; R = ["ridge_a", "ridge_b", "ridge_c"]
rows(N, R, 15, 4, skip={(1, -1)}); add(N, "ridge_keep", 80, 0, FACE_WEST); add(N, "ridge_observatory", 57, -19, 0); add(N, "ridge_forge", 51, 17, 180); add(N, "ridge_a", 63, 17, 180)
for i in range(4): add(N, R[(i + 1) % 3], -6 + i * 12, -30, 180); add(N, R[(i * 2) % 3], -6 + i * 12, 30, 0)
W = [(-22, -46), (-22, 46), (76, 46), (76, -46)]; wall(N, "ridge_wall", [W[1], W[2]], "ridge_tower"); wall(N, "ridge_wall", [W[3], W[0]], "ridge_tower"); wall(N, "ridge_wall", [(-22, -42.6), (-22, -9)]); wall(N, "ridge_wall", [(-22, 9), (-22, 42.6)]); add(N, "ridge_tower", -22, -9, 90); add(N, "ridge_tower", -22, 9, 90)
pave(N, 40, 76, -14, 14)

# Frostmere: log and stone chalets under the hold.
N = "Frostmere"; R = ["frost_a", "frost_b", "frost_c"]
for i in range(5):
    for s in (-1, 1): add(N, R[(i + (s > 0)) % 3], -9 + i * 12, s * (15 + i % 2 * 3 - 3.9), 180 if s > 0 else 0)
add(N, "frost_hold", 82, 19, 180); add(N, "frost_c", 62, 14, 180); add(N, "frost_a", 64, -13, 0); add(N, "frost_b", 78, -13, 0); add(N, "frost_c", 91, -13, 0)
wall(N, "frost_wall", [(-16, 41), (56, 41)], "ridge_tower"); add(N, "frost_b", 14, 31, 0); add(N, "frost_a", 30, 31, 0)

# Alder Hollow: a ring of cottages round the fire, the domed academy, the grey guild hall, a timber wall.
N = "Alder Hollow"; R = ["alder_a", "alder_b", "alder_c", "alder_d"]
for h in range(10):
    a = (h - 4.5) * .493
    if h != 5: add(N, R[(h * 3) % 4], 17 + 22.1 * math.cos(a), 21.1 * math.sin(a), 90 + math.degrees(a), .95)
add(N, "alder_academy", 62, 0, FACE_WEST); add(N, "alder_hall", -17, -10.5, 0); add(N, "alder_b", -13, 10.5, 180); add(N, "alder_d", -25, 10.5, 180); add(N, "alder_fountain", 27, 0)
add(N, "alder_gate", -38, 0, FACE_WEST); wall(N, "alder_wall", [(-38, 7.6), (-38, 28), (-10, 44), (12.4, 44)], "alder_tower", False); wall(N, "alder_wall", [(27.6, 44), (50, 44), (80, 26), (80, -26), (50, -44), (27.6, -44)], "alder_tower", False); wall(N, "alder_wall", [(12.4, -44), (-10, -44), (-38, -28), (-38, -7.6)], "alder_tower", False); add(N, "alder_gate", 20, 44, 0); add(N, "alder_gate", 20, -44, 180)

# Rivergate Quay: timber fronts to the bridge, stone quays on both banks, the mill, a gate on the far side.
N = "Rivergate Quay"; R = ["quay_a", "quay_b", "quay_c", "quay_d"]
for i in range(5):
    for s in (-1, 1): add(N, R[(i * 2 + (s > 0) * 3 + i // 2) % 4], -15 - i * 12, s * 10 + (-4 if i == 3 else -7 if i == 4 else -2 if i == 2 else 0), 180 if s > 0 else 0)
add(N, "quay_mill", 21.5, 26, 180); add(N, "quay_c", 5, 25, 180); add(N, "quay_b", -5.5, -24, 0); add(N, "quay_d", 5, 43, 180); add(N, "quay_a", 17, 44, 180)
add(N, "river_gate", 76, -3.4, FACE_WEST)
for i, x in enumerate((90, 102, 114)): c = -5.4 - (x - 88) * .24; add(N, R[(i + 2) % 4], x, c - 10.5, 0); add(N, R[(i * 3) % 4], x, c + 10.5, 180)
wall(N, "quay_wall", [(14.5, -29), (21.6, -9.5)][::-1]); wall(N, "quay_wall", [(30., 55), (28.3, 38.5)]); wall(N, "quay_wall", [(24.6, 17), (23, 10)])

# Shadowfen: crooked boards and moss inside a palisade; the road runs straight through.
N = "Shadowfen"; R = ["fen_a", "fen_b", "fen_c"]
rows(N, R, 15, 4, skip={(1, -1)}); add(N, "fen_hall", 52, -13.5, 0); add(N, "fen_b", 48, 11.5, 180); add(N, "fen_a", 60, 12.5, 180); [add(N, R[i % 3], 4 + i * 15, 29, 0) for i in range(3)]
W = [(-26, 9), (-26, 34), (0, 47), (56, 47), (76, 32), (76, 10)]; wall(N, "fen_wall", W); wall(N, "fen_wall", [(76, -6), (76, -32), (56, -44), (0, -44), (-26, -30), (-26, -7)]); [add(N, "fen_tower", *p, 90) for p in ((-26, 9), (-26, -7), (76, 10), (76, -6), (56, 47), (0, -44))]

# Baywatch: painted boards, a net loft, the lighthouse and jetties down the shore.
N = "Baywatch"; R = ["bay_a", "bay_b", "bay_c"]
rows(N, R, 15, 4, skip={(1, -1)}); add(N, "bay_loft", 50, 0, FACE_WEST, 1.15); add(N, "bay_b", 44, 13.5, 180); add(N, "bay_a", 56, 17, 180); add(N, "bay_c", 45, -13, 0)
for i in range(5): add(N, R[(i * 2) % 3] if i != 2 else "bay_loft", -26 + i * 13, 33, 0)
add(N, "bay_light", -50, 40, 90); add(N, "bay_a", -30, -11, 0); add(N, "bay_c", -30, 12, 180)

# Greenvale: thatch round a green, a barn and the windmill.
N = "Greenvale"; R = ["vale_a", "vale_b", "vale_c"]
for i in range(4): add(N, R[i % 3], 12.3 * i, 28.5, 180)
add(N, "vale_mill", 53, 10, 75); add(N, "vale_b", 34.5, 15.6, 162); add(N, "vale_barn", -43, 14, -90); add(N, "vale_c", 20, -30, 0); add(N, "vale_a", 4, -31, 4); add(N, "vale_b", 60, 32, 200)

# Hearthhaven: the baked houses are swapped where they stand; the castle rises behind the rampart.
N = "Hearthhaven"
add(N, "haven_castle", 55, 0, FACE_WEST); [add(N, m, x, y, 0) for m, x, y in (("haven_b", -13, -41), ("haven_a", -2, -42), ("haven_c", 9.5, -40), ("haven_b", 21, -36))]; add(N, "haven_c", 8, 43, 180); add(N, "haven_a", 20, 42, 180)

# The observatory stands on a terrace of its own; the lanes, hamlets and yards worked out by fill.py come last.
import json, os
_f = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fill.json")
if os.path.exists(_f): [PLANS[t].extend((m, x, y, a, s) for m, x, y, a, s in p) for t, p in json.load(open(_f)).items()]
