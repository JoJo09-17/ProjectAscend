"""Deterministic particle/grid coupling experiment. Run with Python, NumPy and Pillow.

Units are grid cells and seconds. Both arms use the collocated divergence, Jacobi
and gradient stencils from NinjaCanvasFlip.usf, without the production marker merge.
Only the pressure-delta gather back to the persistent source particles is toggled.
"""
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

SIZE = 80
DT = 1 / 60
STOP = 50
LIFETIME = 78
OUTPUT = Path(__file__).resolve().parents[3] / "Saved/FlipCouplingAB"


def weights(position):
    base = np.floor(position).astype(int)
    fraction = position - base
    for y in range(2):
        for x in range(2):
            weight = (fraction[:, 0] if x else 1 - fraction[:, 0]) * (fraction[:, 1] if y else 1 - fraction[:, 1])
            yield (base[:, 1] + y, base[:, 0] + x), weight


def project(velocity, wet):
    vx, vy = velocity.transpose(2, 0, 1)
    divergence = (np.roll(vx, -1, 1) - np.roll(vx, 1, 1) +
                  np.roll(vy, -1, 0) - np.roll(vy, 1, 0)) / 2
    p = np.zeros_like(vx)
    for _ in range(4):
        p = wet * (np.roll(p, 1, 0) + np.roll(p, -1, 0) +
                   np.roll(p, 1, 1) + np.roll(p, -1, 1) - divergence) / 4
    return -1.0 * wet[:, :, None] * np.stack([np.roll(p, -1, a) - np.roll(p, 1, a) for a in (1, 0)], axis=2) / 2


def simulate(feedback):
    rng = np.random.default_rng(2606)
    position = np.empty((0, 2))
    velocity = np.empty_like(position)
    born = np.empty(0, dtype=int)
    stream = np.empty(0, dtype=int)
    frames = []
    metrics = {}
    for frame in range(STOP + LIFETIME + 1):
        if frame < STOP:
            side = np.repeat([-1, 1], 8)
            offsets = rng.uniform(-1, 1, (len(side), 2))
            position = np.vstack((position, np.column_stack((40 + 9 * side, 40 + offsets[:, 1] * 2)) + offsets * .2))
            velocity = np.vstack((velocity, np.column_stack((-side * 30, offsets[:, 1] * .5))))
            stream = np.append(stream, side)
            born = np.append(born, np.full(len(side), frame))
        alive = frame - born < LIFETIME
        position, velocity, stream, born = (a[alive] for a in (position, velocity, stream, born))
        assert np.all((position > 1) & (position < SIZE - 2))
        mass = np.zeros((SIZE, SIZE))
        momentum = np.zeros((SIZE, SIZE, 2))
        stencil = list(weights(position))
        for index, w in stencil:
            np.add.at(mass, index, w)
            np.add.at(momentum, index, w[:, None] * velocity)
        assert np.isclose(mass.sum(), len(position))
        assert np.allclose(momentum.sum(axis=(0, 1)), velocity.sum(axis=0), atol=1e-8)
        grid = momentum / np.maximum(mass[:, :, None], 1e-8)
        delta = project(grid, mass > .00001)
        if feedback:
            for index, w in stencil:
                velocity += w[:, None] * delta[index]
        position += DT * velocity
        if frame == STOP + 20:
            metrics = dict(alive=len(born), crossed_pct=round(100 * np.mean((position[:, 0] - 40) * stream < 0), 2),
                           mean_abs_lateral_speed=round(float(np.abs(velocity[:, 1]).mean()), 3))
        if frame % 2 == 0:
            im = Image.new("RGB", (360, 208), "#101927")
            draw = ImageDraw.Draw(im)
            draw.line((180, 0, 180, 208), fill="#344253")
            for (x, y), side, birth in zip(position, stream, born):
                radius = 2.2 * min(1, (LIFETIME - frame + birth) / (.4 * LIFETIME))
                x, y = (x - 40) * 5 + 180, (y - 40) * 5 + 104
                draw.ellipse((x-radius,y-radius,x+radius,y+radius),fill="#69e3ee" if side < 0 else "#ffbc6b")
            frames.append(im)
    assert not len(position)
    return frames, metrics


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    left, a = simulate(False)
    right, b = simulate(True)
    images = []
    for i, (l, r) in enumerate(zip(left, right)):
        im = Image.new("RGB", (724, 245), "#182436")
        im.paste(l, (0, 37))
        im.paste(r, (364, 37))
        draw = ImageDraw.Draw(im)
        draw.text((8, 3), "A   One-way write", fill="white")
        draw.text((372, 3), "B   FLIP velocity feedback", fill="white")
        draw.text((8, 19), f'{2*i/60:.2f} s   '+('emitting' if 2*i < STOP else 'emission stopped'), fill="#aabfd1")
        images.append(im)
    images[0].save(OUTPUT/'collision.gif', save_all=True, append_images=images[1:], duration=65, loop=0)
    images[(STOP+20)//2].save(OUTPUT/'after-stop.png')
    print(json.dumps(dict(one_way=a, feedback=b), indent=2))


if __name__ == "__main__":
    main()

