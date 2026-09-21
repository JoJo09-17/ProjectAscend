"""Feed the placed NS_Bonfire actor the parameters only a host can supply, so it actually writes.

An unhosted NS_Bonfire writes nothing: its render target, grid size and cell count are all user
parameters that the owning actor has to provide.

    python Scripts/RunEditorPython.py Scripts/SetupBonfireActor.py

Action comes from Saved/BonfireSetup.txt: dump | wire | unwire
"""
from pathlib import Path

import unreal

TARGET_ASSETS = ('NS_Bonfire', 'NS_Bonfire1')
RT_PATH = ('/Game/FluidNinjaLive/UseCases/012_NiagaraParticleCapture/'
           'RenderTargetsNinjaInput/RT_Bonfire')

action = Path(unreal.Paths.project_saved_dir(), 'BonfireSetup.txt').read_text().strip()
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
report = {'action': action}

if not world:
    report['error'] = 'no PIE world'
else:
    targets = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = component.get_asset()
            if asset and asset.get_name() in TARGET_ASSETS:
                targets.append((actor, component))

    report['found'] = [actor.get_name() for actor, _ in targets]
    readbacks = []
    for actor, component in targets:
        entry = {'actor': actor.get_name(), 'asset': component.get_asset().get_name()}
        for name, getter in (
            ('WorldGridExtents', lambda c: c.get_variable_vec2('WorldGridExtents')),
            ('NumCellsX', lambda c: c.get_variable_int('NumCellsX')),
            ('NumCellsY', lambda c: c.get_variable_int('NumCellsY')),
            ('ResolutionMult', lambda c: c.get_variable_float('ResolutionMult')),
            ('ParticleScale', lambda c: c.get_variable_float('ParticleScale')),
            ('GradientScale', lambda c: c.get_variable_float('GradientScale')),
            ('AutoSpriteSize', lambda c: c.get_variable_bool('AutoSpriteSize')),
            ('DepthScale', lambda c: c.get_variable_float('DepthScale')),
            ('VelocityScale', lambda c: c.get_variable_float('VelocityScale')),
            ('ClampVelocity', lambda c: c.get_variable_bool('ClampVelocity')),
            ('TextureRenderTarget', lambda c: c.get_variable_texture_render_target('TextureRenderTarget')),
        ):
            try:
                entry[name] = str(getter(component))
            except Exception as error:
                entry[name] = 'ERR {}'.format(type(error).__name__)
        readbacks.append(entry)

        if action in ('wire', 'unwire'):
            rt = unreal.load_asset(RT_PATH) if action == 'wire' else None
            component.set_variable_texture_render_target('TextureRenderTarget', rt)
            # The render target is handed to a data interface; a live instance keeps the old binding
            # until the system is rebuilt, which is why the write can stay missing after a plain set.
            component.reinitialize_system()
            component.activate(True)
            entry['wired_rt'] = rt.get_path_name() if rt else 'None'
            entry['reinitialized'] = True
    report['components'] = readbacks

Path(unreal.Paths.project_saved_dir(), 'BonfireSetup.json').write_text(
    __import__('json').dumps(report, indent=2))
unreal.log('BONFIRE_SETUP ' + __import__('json').dumps(report))
