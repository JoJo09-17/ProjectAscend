"""Author the small Sky City travel dais using the existing original FBX pipeline."""
import importlib.util
import json
import math
import random
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = ROOT / 'Content/Developers/SkyCity/ArtTools/generate_skycity_meshes.py'
spec = importlib.util.spec_from_file_location('skycity_mesh_source', source)
art = importlib.util.module_from_spec(spec)
spec.loader.exec_module(art)


def build():
    mesh = art.Mesh('SM_SkyCity_TravelDais')
    # A low, bevelled double step, followed by individually laid radial paving.
    art.loft(mesh, [art.ellipse_ring(0, 0, z, r, r, 48) for r, z in
                   [(174, 0), (180, 3), (180, 7), (174, 10)]], ('StoneShade',), cap=True)
    art.loft(mesh, [art.ellipse_ring(0, 0, z, r, r, 48) for r, z in
                   [(164, 9), (169, 12), (169, 17), (164, 20)]], ('Stone',), cap=True)
    for sector in range(12):
        a, b = sector * math.tau / 12 + .006, (sector + 1) * math.tau / 12 - .006
        points = [(r * math.cos(t), r * math.sin(t), 20.15)
                  for r, t in [(22, a), (145, a), (145, b), (22, b)]]
        mesh.quad(points, 'StoneLight' if sector % 3 else 'Stone')
    # Inlaid bands and short compass ticks remain visible while unlit.
    for radius, thickness, material in [(154, 4, 'Teal'), (148, 1.5, 'Gold')]:
        for i in range(48):
            a, b = i * math.tau / 48, (i + 1) * math.tau / 48
            mesh.quad([(r * math.cos(t), r * math.sin(t), 20.4)
                       for r, t in [(radius, a), (radius + thickness, a),
                                    (radius + thickness, b), (radius, b)]], material)
    for i in range(8):
        angle = i * math.tau / 8
        dx, dy = math.cos(angle), math.sin(angle)
        art.panel_line(mesh, [(dx * 127, dy * 127), (dx * 142, dy * 142)], 3, 'Gold', 20.5)
    mesh = mesh.triangulate()
    for indices, _material in mesh.faces:
        normal = art.cross(art.sub(mesh.v[indices[1]], mesh.v[indices[0]]),
                           art.sub(mesh.v[indices[2]], mesh.v[indices[0]]))
        assert sum(v * v for v in normal) > 1.e-12
    folder = ROOT / 'Content/ArtAsset/Scene/Architecture/Source'
    folder.mkdir(parents=True, exist_ok=True)
    art.write_fbx(folder / (mesh.name + '.fbx'), mesh, [])
    art.write_obj(folder / (mesh.name + '.obj'), mesh)
    report = dict(name=mesh.name, triangles=len(mesh.faces), materials=mesh.mats,
                  bounds_cm=mesh.bounds(), collision='none; existing island ground remains authoritative')
    (folder / (mesh.name + '.json')).write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps(report))
    audio = ROOT / 'Content/ArtAsset/Scene/Audio/Source'
    audio.mkdir(parents=True, exist_ok=True)
    rng = random.Random(8427)
    for name, duration in [('S_SkyCityPortalReady', .24), ('S_SkyCityPortalTravel', .3)]:
        samples = []
        for i in range(int(44100 * duration)):
            t = i / 44100.
            envelope = math.sin(math.pi * t / duration) ** 2
            if name.endswith('Ready'):
                value = .1 * envelope * (math.sin(math.tau * 660 * t) + .45 * math.sin(math.tau * 990 * t))
            else:
                value = .1 * envelope * (.45 * rng.uniform(-1., 1.) + math.sin(math.tau * (310 * t + 280 * t * t)))
            samples.append(struct.pack('<h', int(max(-1., min(1., value)) * 32767)))
        with wave.open(str(audio / (name + '.wav')), 'wb') as sound:
            sound.setparams((1, 2, 44100, len(samples), 'NONE', 'not compressed'))
            sound.writeframes(b''.join(samples))


if __name__ == '__main__':
    build()
