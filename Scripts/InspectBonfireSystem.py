"""Read-only (no editor needed): what does the edited NS_Bonfire consist of?

Run with any Python: python Scripts/InspectBonfireSystem.py

The module graph of a Niagara system is not exposed to script, but the generated shader source is
embedded in the .uasset as plain text, which is enough to see which modules run and what they read.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CAPTURE = ROOT / 'Content/FluidNinjaLive/UseCases/012_NiagaraParticleCapture'
EMITTER = ROOT / 'Content/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic.uasset'
SYSTEMS = [CAPTURE / 'NS_Bonfire.uasset', CAPTURE / 'NS_Bonfire1.uasset']


def strings_of(path):
    return set(re.findall(r'[\x20-\x7E\t]{6,}', path.read_text(errors='ignore')))


def report(path):
    if not path.exists():
        print('{}: missing'.format(path.name))
        return
    text = path.read_text(errors='ignore')
    found = strings_of(path)
    print('=== {} ({:.0f} KB)'.format(path.name, path.stat().st_size / 1024))

    emitters = sorted({name for name in re.findall(r'HiddenParticlesUsedAsNinjaInput\d*', text)})
    print('  emitters: {}'.format(emitters or 'none found'))

    modules = ['WriteParticlesToGridBasic', 'WriteGridToRenderTargetBasic', 'Set2DVelocityColor',
               'Grid2D_SetResolution', 'Grid2D_CreateUnitToWorldTransform', 'SpawnRate',
               'SpawnBurst', 'InitializeParticle', 'CurlNoiseForce']
    print('  modules: {}'.format([m for m in modules if any(m in s for s in found)]))

    for pattern, label in (
        (r'Constants\.([A-Za-z0-9_]*)\.WriteParticlesToGridBasic\.([A-Za-z0-9_ ]+)', 'grid-write input'),
        (r'Context\.MapSimStage1_WriteParticlestoGrid\.WriteParticlesToGridBasic\.([A-Za-z0-9_]+) = ([^;]{1,60});', 'stage1 assignment'),
        (r'Constants\.([A-Za-z0-9_]*)\.SpawnRate\.SpawnRate', 'spawn rate'),
        (r'Constants\.([A-Za-z0-9_]*)\.SpawnBurst[A-Za-z0-9_]*\.Spawn Count', 'burst count'),
        (r'Constants\.([A-Za-z0-9_]*)\.EmitterState\.Loop Duration', 'loop duration'),
    ):
        hits = sorted({'{} <- {}'.format(*m) if isinstance(m, tuple) else m
                       for m in re.findall(pattern, text)})
        if hits:
            print('  {}: {}'.format(label, hits[:10]))

    for token in ('LocalSpace', 'SystemLocalToWorldNoScale', 'ViewRayToEmitterPlane',
                  'WriteParticleCirclesToGrid', 'NumCellsX'):
        count = text.count(token)
        if count:
            print('  token {} x{}'.format(token, count))


for system in SYSTEMS:
    report(system)

if EMITTER.exists():
    text = EMITTER.read_text(errors='ignore')
    print('=== NE_ParticleCaptureBasic')
    for pattern in (r'Module\.([A-Za-z0-9_ ]+) if no other module', r'Constants\.[A-Za-z0-9_]+\.([A-Za-z0-9_ ]+?)\.'):
        hits = sorted(set(re.findall(pattern, text)))
        if hits:
            print('  inputs: {}'.format(hits[:24]))
print('DONE')
sys.exit(0)
