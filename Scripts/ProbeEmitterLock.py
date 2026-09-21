"""Probe why NE_ParticleCaptureBasic appears locked: versioning / inheritance / template flags."""
import unreal

PATH = '/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic'
asset = unreal.load_asset(PATH)
print('loaded:', asset is not None, '| class:', asset.get_class().get_name() if asset else None)
if asset is None:
    raise SystemExit

attrs = [n for n in dir(asset) if any(k in n.lower() for k in
         ('version', 'lock', 'inherit', 'template', 'deprecat', 'expos', 'isolat', 'readonly', 'read_only'))]
print('candidate attrs:', attrs)
for name in attrs:
    try:
        value = asset.get_editor_property(name)
    except Exception as error:  # noqa: BLE001
        print(f'   {name}: <{type(error).__name__}: {error}>')
        continue
    text = str(value)
    print(f'   {name} = {text[:160]}')

# Does the system reference it, and with which version?
system = unreal.load_asset('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/NS_Bonfire1')
print('\nsystem loaded:', system is not None)
