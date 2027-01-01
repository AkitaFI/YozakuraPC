"""Bake torso, ribbon and four unbent sleeves from the supplied portraits.

Coordinates in the measurements are columns relative to the character's eye
midpoint and rows in the original 1280 x 720 drawing. The atlas is a cut
pattern, not a render: no face, hair, hands or background are required.
"""
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1] / "assets"
atlas = np.zeros((1024, 1024, 4), dtype=np.uint8)


def fade(x):
    w = np.clip(x, 0., 1.)
    return w * w * (3 - 2 * w)


def interpolate(y, table):
    rows, *columns = np.asarray(table).T
    return [np.interp(y, rows, column) for column in columns]


def cut(name, center, origin, white):
    photo = np.array(Image.open(ROOT / "cast" / f"close_{name}.png").convert("RGBA"))
    y, x = np.mgrid[0:720, -128:128]
    # In the drawing the button line and knot are just off centre.
    dx = 5 if white else -5
    cloth = photo[y, center + dx + x].copy()
    if white:
        widths = [(322, 23), (332, 36), (344, 63), (355, 74), (370, 71),
                  (401, 69), (454, 72), (477, 69), (521, 73), (545, 74), (558, 73)]
        # White forelock lies across the collar. Rebuild the covered piece
        # from the other half of the same collar, under the 3D hair.
        covered = (x > 22) & (x < 67) & (y < 357)
        cloth[covered] = photo[y[covered], center - x[covered]]
        # Cut both moving scarf tails from the blouse; retain the tied
        # centre and the broad red band under the sailor collar.
        cutout = (y >= 418) & (y <= 508) & (abs(x) <= np.interp(
            y, [418, 438, 452, 483, 506], [12, 24, 28, 26, 25]))
        ribbons = cloth[410:511, 94:163].copy()
        atlas[790:891, origin - 34:origin + 35] = ribbons
        cloth[cutout] = photo[y[cutout], center + dx + 30 + abs(x[cutout]) // 5]
        bottom = 552 - .0022 * x * x
        top = 322
    else:
        widths = [(226, 35), (250, 40), (257, 52), (270, 86), (281, 100),
                  (314, 93), (370, 83), (467, 75), (515, 83), (590, 90), (641, 91)]
        top, bottom = 227, 644
    width, = interpolate(y, widths)
    opacity = fade((width - abs(x)) / 6) * fade((y - top) / 3) * fade((bottom - y) / 5)
    cloth[:, :, 3] = np.rint(cloth[:, :, 3] * opacity).astype(np.uint8)
    atlas[:720, origin - 128:origin + 128] = cloth

    # Centre line and exposed half-width of each sleeve from shoulder to
    # cuff. The right sleeve on the blue-haired figure is behind her hair;
    # mirror the unobstructed sleeve instead of printing hair on the cloth.
    blue = [(347, -75, 4), (361, -77, 9), (398, -81, 11), (437, -84, 13),
            (478, -90, 14), (501, -90, 14), (524, -92, 16), (543, -93, 17),
            (570, -96, 24), (610, -109, 22), (637, -113, 18), (655, -116, 18)]
    red = [[(272, -98, 3), (291, -96, 14), (320, -106, 23), (361, -123, 32),
            (389, -143, 30), (417, -159, 30), (433, -160, 28), (475, -144, 28),
            (502, -131, 27), (525, -126, 20), (546, -134, 7)],
           [(283, 104, 3), (296, 102, 16), (314, 103, 18), (373, 108, 21),
            (422, 110, 23), (455, 113, 22), (477, 115, 22), (522, 119, 22),
            (592, 119, 24), (636, 119, 20)]]
    t, u = np.mgrid[0:448, -59:60]
    for half, side in enumerate((-1, 1)):
        path = blue if white else red[half]
        joint = 506 if white else (422 if half == 0 else 452)
        v = np.interp(t, [0, 240, 447], [path[0][0], joint, path[-1][0]])
        c, w = interpolate(v, path)
        offset = np.sin(np.clip(u / 24., -np.pi / 2, np.pi / 2))
        if white and half == 1:
            offset = -offset
        sample = photo[np.rint(v).astype(int), np.rint(center + c + w * offset).astype(int)].copy()
        sample[:, :, 3] = np.rint(sample[:, :, 3] * fade((39 - abs(u)) / 11) *
                                  fade(t / 18.) * fade((447 - t) / 18.)).astype(np.uint8)
        pivot = origin + 192 * side
        atlas[:448, pivot - 59:pivot + 60] = sample


cut("taiyo", 791, 256, False)
cut("mutsumi", 466, 768, True)
# Two narrow hair islands occupy the unused lower-right corner. Resample
# each lock in its own frame, with its light strip on the outside. Exclude
# the blouse, background and transparent fringe before edge extension.
def side_locks():
    source = np.asarray(Image.open(ROOT / "cast" / "close_mutsumi.png").convert("RGBA"))
    rows = [280, 309, 335, 360, 395, 430, 466, 508, 542, 575, 606, 629, 649, 667]
    for origin, side, inner, outer in [
        (911, -1, [49, 54, 57, 83, 91, 97, 102, 107, 116, 126, 135, 135, 145, 150],
         [84, 86, 90, 95, 103, 114, 125, 138, 147, 155, 160, 158, 151, 150]),
        (973, 1, [70, 69, 66, 83, 91, 91, 91, 90, 92, 100, 107, 109, 119, 129],
         [84, 86, 89, 94, 99, 106, 115, 128, 140, 149, 155, 155, 138, 130]),
    ]:
        for y in range(272, 677):
            lo, hi = np.interp(y, rows, inner), np.interp(y, rows, outer)
            strip = source[y, 466 + side * np.arange(int(lo), int(hi)+1)].astype(float)
            mask = ((strip[:, 2] > 52) & (strip[:, 2] > strip[:, 0]*1.55)
                    & (strip[:, 0] < 89) & (strip[:, 3] > 170))
            line = strip[mask, :3]
            u = np.clip(np.arange(-6, 49)/42., 0, 1)
            if len(line) > 3:
                rgb = np.stack([np.interp(u, np.linspace(0, 1, len(line)), ch) for ch in line.T], axis=1)
            else:
                rgb = np.tile([33., 42., 83.], (len(u), 1))
            rgb *= (.77+.23*fade((1-u)*15)*fade(u*11))[:, None]
            atlas[506+y-280,origin-6:origin+49,:3] = np.rint(rgb).astype(np.uint8)
            atlas[506+y-280,origin-6:origin+49,3] = 255


side_locks()
Image.fromarray(atlas).save(ROOT / "roam" / "uniforms.png", optimize=True)
