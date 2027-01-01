"""Draw lb_cloud.png, the tiling cloud map for M_SkyCycle. Needs numpy and pillow.

Red is large billowing cloud, green is broken detail for its edges, blue is long
wind-drawn streaks for the high layer. Compare with Rolling Meadow and Distant
Ruins, Meadow Watchtower and Moonlit City Approach in Reference Art.
"""
import os
import numpy as np
from PIL import Image

N = 1024
Y, X = np.mgrid[0:N, 0:N] / N


def gradient(x, y, fx, fy, seed):
    rng = np.random.default_rng(seed)
    turn = rng.uniform(0, 2 * np.pi, (fy, fx))
    gx, gy = np.cos(turn), np.sin(turn)
    x, y = (x % 1) * fx, (y % 1) * fy
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = x - i, y - j
    s, t = (w * w * w * (w * (w * 6 - 15) + 10) for w in (u, v))
    def corner(a, b):
        k, l = (j + b) % fy, (i + a) % fx
        return gx[k, l] * (u - a) + gy[k, l] * (v - b)
    top = corner(0, 0) + s * (corner(1, 0) - corner(0, 0))
    low = corner(0, 1) + s * (corner(1, 1) - corner(0, 1))
    return 1.5 * (top + t * (low - top))


def cells(x, y, f, seed):
    rng = np.random.default_rng(seed)
    px, py = rng.random((2, f, f))
    x, y = (x % 1) * f, (y % 1) * f
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    best = np.full(x.shape, 9.)
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            k, l = (j + b) % f, (i + a) % f
            best = np.minimum(best, (i + a + px[k, l] - x) ** 2 + (j + b + py[k, l] - y) ** 2)
    return 1 - np.sqrt(best)


def layers(x, y, fx, fy, count, seed, keep=.5):
    return sum(keep ** k * gradient(x, y, fx << k, fy << k, seed + k) for k in range(count))


def even(a):
    """Spread the values evenly, so a threshold in the shader is a share of the sky."""
    rank = np.empty(a.size)
    rank[np.argsort(a, axis=None)] = np.linspace(0, 1, a.size)
    return rank.reshape(a.shape)


wx, wy = layers(X, Y, 4, 4, 4, 10), layers(X, Y, 4, 4, 4, 30)
qx, qy = X + .055 * wx, Y + .055 * wy
billow = sum(.52 ** k * cells(qx, qy, 5 << k, 50 + k) for k in range(5))
big = even(1.25 * layers(qx, qy, 3, 3, 7, 70, .52) + .62 * billow)
fine = even(sum(.6 ** k * cells(X + .02 * wx, Y + .02 * wy, 11 << k, 90 + k) for k in range(4)) + .7 * layers(X, Y, 9, 9, 5, 95))
streak = even(layers(X + .10 * wy, Y + .03 * wx, 2, 7, 6, 120, .58))
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "SourceAssets", "tex", "lb_cloud.png")
Image.fromarray((np.dstack([big, fine, streak]) * 255).astype("uint8")).save(out)
