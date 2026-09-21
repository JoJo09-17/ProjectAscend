"""把工作正常的 NS_Bonfire1（角色身上）与我的测试宿主逐变量对比，找出"写了"和"没写"的差别。

    python Scripts/RunEditorPython.py Scripts/DiffBonfireVariables.py
"""
import json
from pathlib import Path

import unreal

VARIABLES = ('TextureRenderTarget', 'WorldGridExtents', 'NumCellsX', 'NumCellsY', 'ResolutionMult',
             'ParticleScale', 'GradientScale', 'AutoSpriteSize', 'DepthScale', 'VelocityScale',
             'ClampVelocity', 'ProjectileDirection')

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
world = editor.get_game_world()
report = {}

if not world:
    report['error'] = 'no pie world'
else:
    entries = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = component.get_asset()
            if not asset or 'Bonfire' not in asset.get_name():
                continue
            entry = {'asset': asset.get_name(), 'actor': actor.get_name(),
                     'component': component.get_name()}
            for name in VARIABLES:
                try:
                    if name in ('NumCellsX', 'NumCellsY'):
                        entry[name] = component.get_variable_int(name)
                    elif name in ('ParticleScale', 'GradientScale', 'DepthScale', 'VelocityScale',
                                  'ResolutionMult'):
                        entry[name] = round(component.get_variable_float(name), 4)
                    elif name == 'WorldGridExtents':
                        v = component.get_variable_vec2(name)
                        entry[name] = [round(v.x, 1), round(v.y, 1)]
                    elif name == 'TextureRenderTarget':
                        rt = component.get_variable_texture_render_target(name)
                        entry[name] = rt.get_path_name() if rt else None
                    elif name in ('AutoSpriteSize', 'ClampVelocity'):
                        entry[name] = component.get_variable_bool(name)
                    elif name == 'ProjectileDirection':
                        v = component.get_variable_vec3(name)
                        entry[name] = [round(v.x, 2), round(v.y, 2), round(v.z, 2)]
                except Exception as error:
                    entry[name] = 'ERR {}'.format(type(error).__name__)
            entries.append(entry)
    report['components'] = entries

Path(unreal.Paths.project_saved_dir(), 'BonfireVariableDiff.json').write_text(
    json.dumps(report, indent=2))
unreal.log('BONFIRE_DIFF ' + json.dumps(report))
