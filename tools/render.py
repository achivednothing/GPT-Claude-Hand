"""Render the rotating copper starburst over the hand animation in the bundled film."""

import argparse
import math
import os
import struct
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parents[1]
ASSETS = HERE / "assets"
R, C = 120, 320
H, W = R * 9, C * 6
TURN = 300
S = 10
F = np.float32
GLYPHS = ".:~-=+xvoaenq&0OK@%8WMB#$|/\\"


def read(name):
    blob = Path(name).read_bytes()
    sig, k, n = struct.unpack_from("<4sII", blob)
    if sig != b"GLY1" or n != 600 or not 1 <= k <= 65535:
        raise ValueError("Not a valid film")
    pos = 12 + 216 * k
    pal = np.frombuffer(blob, "u1", k * 216, offset=12).reshape(k, 9, 6, 4)
    frame = np.zeros(R * C, "<u2")
    out = []
    for i in range(n):
        (c,) = struct.unpack_from("<I", blob, pos)
        pos += 4
        edits = np.frombuffer(blob, "<u2", 2 * c, offset=pos).reshape(-1, 2)
        pos += 4 * c
        if not (
            0 < c <= 38400
            and (i % TURN or c == 38400)
            and np.all(edits[1:, 0] > edits[:-1, 0])
            and edits[:, 0].max() < 38400
            and edits[:, 1].max() < k
        ):
            raise ValueError("Bad delta")
        frame[edits[:, 0]] = edits[:, 1]
        out.append(frame.copy())
    if pos != len(blob):
        raise ValueError("Extra bytes")
    return pal[..., 2::-1].copy(), np.stack(out).reshape(n, R, C)


def mask(ch, font):
    asc, desc = font.getmetrics()
    a = Image.new("L", (52, asc + desc + 12))
    ImageDraw.Draw(a).text((26, asc + 5), ch, font=font, anchor="ms", fill=255)
    if not a.getbbox():
        raise ValueError(ch)
    a = a.crop(a.getbbox())
    k = min(5.45 / a.width, 8 / a.height, 0.178)
    a = a.resize(
        (max(1, round(a.width * k)), max(1, round(a.height * k))),
        Image.Resampling.LANCZOS,
    )
    b = Image.new("L", (6, 9))
    y = (9 - a.height) // 2
    if ch == ".":
        y = 8 - a.height
    b.paste(a, ((6 - a.width) // 2, y))
    return (np.asarray(b, dtype=F) / 255) ** 0.83


def build_palette():
    font = ImageFont.truetype(
        str(Path(os.environ["WINDIR"]) / "Fonts" / "consolab.ttf"), 64
    )
    ramp = [
        (61, 14, 9),
        (145, 42, 19),
        (205, 69, 34),
        (231, 91, 42),
        (247, 104, 57),
        (255, 122, 75),
        (255, 145, 98),
        (255, 201, 156),
    ]
    t = np.linspace(0, 1, 80)
    color = np.stack(
        [np.interp(t, np.linspace(0, 1, len(v)), v) for v in zip(*ramp)], axis=-1
    )
    glyphs = np.stack([mask(c, font) for c in GLYPHS])
    # The original uses a fixed, zero-preserving curve. Set the copper ramps in that same space.
    a = glyphs[None, :, :, :, None] * color[:, None, None, None, :]
    return (
        np.rint((np.clip(a / 232, 0, 1) ** 0.83) * 254)
        .astype("u1")
        .reshape(-1, 9, 6, 3)
    )


def ids(chars):
    return np.array([GLYPHS.index(c) for c in chars], np.int32)


class Copper:
    def __init__(self, ref, offset):
        self.outline = np.load(ASSETS / "outline.npy", allow_pickle=False)
        self.ref = ref
        self.offset = offset
        # Use the front pose for the vertical axis throughout the rotation.
        rows = np.flatnonzero(ref[0, :, 128:194].any(axis=1))
        self.top, self.height = int(rows[0]), int(rows[-1] - rows[0] + 1)
        self.dith, self.swap, self.ink = np.random.default_rng(1716).random(
            (3, 120, 320), dtype=F
        )
        self.ramp = ids("..:~=+xvoae0%K8&WMB#@M8")
        self.sub = ids("..:-=+xoeqnqK%&0$#MB8W#")

    def project(self, w, h, i):
        # Cross-section of a solid extrusion. The leading face travels right, as the logo spins.
        theta = math.tau * i / 150
        c, s = math.cos(theta), math.sin(theta)
        depth = 0.455
        width = abs(c) + depth * abs(s)
        u = (np.arange(w * S, dtype=F) + 0.5) / (w * S) - 0.5
        v = (np.arange(h * S, dtype=F) + 0.5) / (h * S) - 0.5
        x = u * width
        xx, yy = np.meshgrid(u, v)
        surface = np.zeros_like(xx)
        face = np.zeros_like(xx)
        zbuf = np.full_like(xx, -5)
        a = self.outline[:-1]
        b = self.outline[1:]
        delta = b - a
        # Intersect the extruded outline with one scanline at a time. A z-buffer keeps
        # mirrored backs and occluded blades correct even when the mark is nearly edge-on.
        if abs(s) > 0.00001:
            for k, ((x0, y0), (dx, dy)) in enumerate(zip(a, delta)):
                if abs(dy) < 1e-10:
                    continue
                start = max(0, math.ceil((min(y0, y0 + dy) + 0.5) * h * S - 0.5))
                end = min(h * S, math.ceil((max(y0, y0 + dy) + 0.5) * h * S - 0.5))
                if start >= end:
                    continue
                row = slice(start, end)
                base = x0 + (v[row, None] - y0) * dx / dy
                along = (x[None, :] - c * base) / s
                z = -s * base + c * along
                visible = (abs(along) <= depth / 2) & (z > zbuf[row])
                nx, ny = dy / math.hypot(dx, dy), -dx / math.hypot(dx, dy)
                if nx * s > 0:
                    nx, ny = -nx, -ny
                spec = abs(s) ** 1.85
                band = np.exp(-(((v[row, None] + 0.16) / 0.27) ** 2))
                # The bevel catches a fine bright rim; the valleys between rays stay dark.
                value = (
                    0.09
                    + 0.31 * spec
                    + 0.12 * band
                    + 0.15 * (-ny)
                    + 0.105 * nx * c
                    - 0.06 * v[row, None]
                )
                value = (
                    value
                    + 0.21 * np.exp(-(((abs(along) - 0.215) / 0.019) ** 2))
                    + 0.32 * z
                )
                value = np.clip(value + 0.11 * (1 - abs(ny)) ** 4, 0.09, 0.96)
                surface[row][visible] = value[visible]
                zbuf[row][visible] = z[visible]
        if abs(c) > 0.00001:
            edge = math.copysign(depth / 2, c)
            poly = [
                ((px * c + edge * s) / width + 0.5, py + 0.5) for px, py in self.outline
            ]
            stencil = Image.new("L", (w * S, h * S))
            ImageDraw.Draw(stencil).polygon(
                [(round(xp * (w * S - 1)), round(yp * (h * S - 1))) for xp, yp in poly],
                fill=255,
            )
            sel = np.asarray(stencil) > 0
            # The near cap is always closer than a side at the same projected position.
            # Let the light track a whole ten-second loop across the two rotations.
            glint = np.exp(
                -(
                    (
                        (
                            xx
                            + 0.6 * yy
                            - 0.43
                            * math.sin(2 * theta + 0.6 + 0.23 * math.sin(theta / 2))
                        )
                        / 0.13
                    )
                    ** 2
                )
            )
            value = (
                0.68
                + 0.115 * abs(c)
                - 0.085 * yy
                - 0.065 * xx
                + 0.145 * glint
                - 0.245 * max(0, -math.sin(2 * theta)) ** 2
            )
            surface[sel] = value[sel]
            face[sel] = 1

        def shrink(a):
            return a.reshape(h, S, w, S).mean((1, 3), dtype=F)

        return shrink(surface), shrink((surface > 0).astype(F)), shrink(face)

    def __call__(self, i):
        out = self.ref[i].copy()
        xs = np.flatnonzero(out[:, 128:194].any(axis=0))
        x0 = 128 + int(xs.min())
        y0, h = self.top, self.height
        w = int(np.ptp(xs) + 1)
        out[:, 128:194] = 0
        sl = np.s_[y0 : y0 + h, x0 : x0 + w]
        lum, alpha, front = self.project(w, h, i)
        gy, gx = np.gradient(alpha)
        ink = self.ink[sl]
        swap = self.swap[sl]
        dith = self.dith[sl]
        brightness = lum / np.maximum(0.05, alpha)
        shade = np.clip(brightness * (alpha**0.55) + 0.05 * (dith - 0.5), 0, 1)
        density = np.clip(
            (0.88 * brightness + 0.12 + 0.055 * front) * alpha**0.62
            + 0.1 * (ink - 0.5),
            0,
            1,
        )
        level = np.rint(density * (len(self.ramp) - 1)).astype(int)
        ch = np.where(swap > 0.48, self.ramp[level], self.sub[level])
        diagonal = np.where(gx * gy > 0, GLYPHS.index("/"), GLYPHS.index("\\"))
        tangent = np.where(
            abs(gx) > 2 * abs(gy),
            GLYPHS.index("|"),
            np.where(abs(gy) > 1.9 * abs(gx), GLYPHS.index("="), diagonal),
        )
        ch = np.where(
            (alpha < 0.48) & (alpha > 0.15) & (np.hypot(gx, gy) > 0.11), tangent, ch
        )
        live = alpha > 0.055
        # Preserve the measured extent at the four tips even for grazing antialiased rays.
        for d in (0, -1):
            live[d, int(alpha[d, :].argmax())] = True
            live[int(alpha[:, d].argmax()), d] = True
        out[sl] = np.where(
            live, self.offset + np.rint(shade * 79).astype(int) * len(GLYPHS) + ch, 0
        )
        return out


def write_gly(target, pal, grids):
    bgra = np.full((*pal.shape[:-1], 4), 255, "u1")
    bgra[..., :3] = pal[..., ::-1]
    with target.open("xb") as fh:
        fh.write(struct.pack("<4sII", b"GLY1", len(pal), len(grids)))
        fh.write(bgra.tobytes())
        for i, frame in enumerate(grids):
            pos = (
                np.arange(frame.size)
                if i % TURN == 0
                else np.flatnonzero(frame != grids[i - 1])
            )
            fh.write(struct.pack("<I", len(pos)))
            fh.write(np.column_stack((pos, frame.ravel()[pos])).astype("<u2").tobytes())


def create(target):
    atlas, frames = read(ASSETS / "duet.gly")
    ref = frames[:TURN]
    # The first turn supplies both hands and the horizontal envelope of each pose.
    if atlas[0].any():
        raise ValueError("Missing black tile")
    c = Copper(ref, len(atlas))
    pal = np.concatenate([atlas, build_palette()])
    with ThreadPoolExecutor(max_workers=min(5, os.cpu_count() or 1)) as pool:
        star = np.stack(list(pool.map(c, range(TURN))))
    grids = np.concatenate([ref, star])
    # Compact the palette to just the tiles that appear in the result.
    referenced, index = np.unique(grids, return_inverse=True)
    write_gly(target, pal[referenced], index.reshape(grids.shape))
    print(len(referenced), "tiles,", target.stat().st_size, "bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New .gly file to create")
    args = parser.parse_args()
    if args.output.suffix.lower() != ".gly" or args.output.exists():
        parser.error("Use a new .gly output path")
    create(args.output)
