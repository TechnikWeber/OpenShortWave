"""The screen on the display of the 3D image (render3d.py), with numpy and Pillow only, so that it can be tried
without KiCad: put_screen() lays a picture onto the display of a render, where a second render of the same view shows
the active area pure green."""
import sys

import numpy as np
from PIL import Image


def erode(a):
    """A boolean image shrunk by one pixel."""
    e = a.copy()
    e[1:-1, 1:-1] &= a[:-2, 1:-1] & a[2:, 1:-1] & a[1:-1, :-2] & a[1:-1, 2:]
    e[0, :] = e[-1, :] = e[:, 0] = e[:, -1] = False
    return e


def dilate(a):
    """A boolean image grown by one pixel."""
    d = a.copy()
    d[1:, :] |= a[:-1, :]
    d[:-1, :] |= a[1:, :]
    d[:, 1:] |= a[:, :-1]
    d[:, :-1] |= a[:, 1:]
    return d


def corners(inside):
    """The corners of the convex four-sided area `inside` (a boolean image), clockwise from the top left: the
    farthest edge point from the centre is a corner, the farthest from it the opposite one, the farthest on either
    side of that diagonal the other two; then a straight line through each edge, between the corners, and their
    crossings."""
    ys, xs = np.nonzero(inside & ~erode(inside))
    pts = np.stack([xs, ys], 1).astype(float)
    c = pts.mean(0)
    a = pts[np.argmax(((pts - c) ** 2).sum(1))]
    b = pts[np.argmax(((pts - a) ** 2).sum(1))]
    n = np.array([a[1] - b[1], b[0] - a[0]])
    side = (pts - a) @ n
    quad = [a, pts[np.argmax(side)], b, pts[np.argmin(side)]]
    lines = []
    for p, q in zip(quad, quad[1:] + quad[:1]):
        d = (q - p) / np.linalg.norm(q - p)
        t = (pts - p) @ d
        off = np.abs((pts - p) @ np.array([-d[1], d[0]]))
        length = np.linalg.norm(q - p)
        sel = pts[(off < 4) & (t > 0.1 * length) & (t < 0.9 * length)]
        m = sel.mean(0)
        u = np.linalg.svd(sel - m)[2][0]                     # the direction of the edge
        lines.append((m, u))
    out = []
    for (m1, u1), (m2, u2) in zip(lines[-1:] + lines[:-1], lines):   # each corner: the edge before and after it
        s = np.linalg.solve(np.array([u1, -u2]).T, m2 - m1)
        out.append(m1 + s[0] * u1)
    out = np.array(out)
    top = min(range(4), key=lambda i: (out[i][1] + out[(i + 1) % 4][1]))           # the edge highest in the image
    i0 = top if out[top][0] < out[(top + 1) % 4][0] else (top + 1) % 4               # its left end
    step = 1 if (top + 1) % 4 != i0 else -1
    return np.array([out[(i0 + k * step) % 4] for k in range(4)])


def homography(src, dst):
    """The 3 x 3 matrix that maps the four points src onto dst."""
    rows = []
    for (x, y), (u, v) in zip(src, dst):
        rows.append([x, y, 1, 0, 0, 0, -u * x, -u * y, -u])
        rows.append([0, 0, 0, x, y, 1, -v * x, -v * y, -v])
    return np.linalg.svd(np.array(rows))[2][-1].reshape(3, 3)


def put_screen(base, keyed, ui, whole=None):
    """base with the picture ui on the display, where keyed (the same view, the active area green) shows it. whole: the
    view that gives the corners of the active area, if something hides a part of it in keyed."""
    b = np.asarray(base, dtype=np.float32) / 255
    k = np.asarray(keyed, dtype=np.float32) / 255
    green = lambda im: im[..., 1] - np.maximum(im[..., 0], im[..., 2])
    # green in the key render that is not green in the first (the Pico and the green terminals are both)
    m = np.clip((green(k) - np.clip(green(b), 0, None)) / 0.25, 0, 1) * (k[..., 3] > 0)
    # the ray tracer's noise makes specks of green elsewhere too: only the large area counts, the screen
    inside = m > 0.5
    core = inside
    for _ in range(5):
        core = erode(core)
    if core.sum() < 2000:
        sys.exit("render3d: no screen in the key render")
    for _ in range(10):
        core = dilate(core) & inside
    inside = core
    m = m * dilate(dilate(core))
    if whole is not None:
        put = np.asarray(whole, dtype=np.float32) / 255
        core = (green(put) > 0.6) & (put[..., 3] > 0)
        for _ in range(5):
            core = erode(core)
        for _ in range(5):
            core = dilate(core)
    quad = corners(core)
    uw, uh = ui.size
    h = homography(quad, [(0, 0), (uw, 0), (uw, uh), (0, uh)])     # image -> screen pixels
    ys, xs = np.nonzero(m > 0)
    p = h @ np.stack([xs + 0.5, ys + 0.5, np.ones_like(xs, dtype=float)])
    u, v = p[0] / p[2] - 0.5, p[1] / p[2] - 0.5
    src = np.asarray(ui.convert("RGB"), dtype=np.float32) / 255
    u0, v0 = np.clip(np.floor(u).astype(int), 0, uw - 2), np.clip(np.floor(v).astype(int), 0, uh - 2)
    fu, fv = np.clip(u - u0, 0, 1)[:, None], np.clip(v - v0, 0, 1)[:, None]
    pix = ((src[v0, u0] * (1 - fu) + src[v0, u0 + 1] * fu) * (1 - fv)
           + (src[v0 + 1, u0] * (1 - fu) + src[v0 + 1, u0 + 1] * fu) * fv)
    glass = b[ys, xs, :3]
    shine = np.clip(glass - np.percentile(glass[inside[ys, xs]], 20, axis=0), 0, None)   # the highlights
    pix = np.clip(pix * 0.95 + shine, 0, 1)
    w = m[ys, xs][:, None]
    out = b.copy()
    out[ys, xs, :3] = glass * (1 - w) + pix * w
    print(f"screen corners in the render: {np.round(quad).astype(int).tolist()}")
    return Image.fromarray((out * 255 + 0.5).astype(np.uint8), "RGBA")
