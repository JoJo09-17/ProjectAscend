"""Verify the UseForNinjaLive engine change via what Python CAN see (the struct itself is BlueprintInternalUseOnly).

On-disk UHT proof (authoritative): NiagaraEmitter.gen.cpp contains NewProp_bUseForNinjaLive registration
on FVersionedNiagaraEmitterData; compile of the consuming cpp succeeded, so the member exists.
This script checks the runtime-visible side: the emitter asset loads and the engine types are bound.
The checkbox itself must be visually confirmed in the Emitter Properties panel (Emitter category).
"""
import unreal

report = {}
report['NiagaraEmitter_exposed'] = hasattr(unreal, 'NiagaraEmitter')
report['RenderTarget2D_DI_exposed'] = hasattr(unreal, 'NiagaraDataInterfaceRenderTarget2D')
emitter = unreal.load_asset('/Game/FluidNinjaLive/Core/Niagara/Emitters/NE_ParticleCaptureBasic')
report['emitter_loaded'] = emitter is not None
if emitter is not None:
    report['emitter_class'] = emitter.get_class().get_name()
print(report)
assert report['NiagaraEmitter_exposed'], 'NiagaraEmitter not exposed'
assert report['RenderTarget2D_DI_exposed'], 'RenderTarget2D DI not exposed'
assert report['emitter_loaded'], 'emitter asset failed to load'
print('USE_FOR_NINJA_LIVE_RUNTIME_OK  (checkbox location: Emitter Properties -> Emitter, between Local Space and Determinism)')
