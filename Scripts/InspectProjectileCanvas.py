"""Read-only snapshot of the projectile capture graph and live canvas bindings."""
import json
from pathlib import Path
import unreal

out = Path(unreal.Paths.project_saved_dir()) / 'ProjectileCanvas'
out.mkdir(exist_ok=True)
lib = unreal.AscendEnergyEditorLibrary
system = unreal.load_asset('/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile')
(out / 'system.txt').write_text('\n'.join(lib.describe_niagara_script_graph(system)), encoding='utf-8')
(out / 'writers.txt').write_text('\n'.join(lib.describe_system_write_calls(system)), encoding='utf-8')
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
world = editor.get_game_world() or editor.get_editor_world()
report = {'world': world.get_name(), 'actors': []}
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
    if not any(s in actor.get_name() for s in ('PlayerCharacter', 'EnergyOrb', 'NiagaraActor')):
        continue
    item = {'actor': actor.get_name(), 'components': []}
    for comp in actor.get_components_by_class(unreal.SceneComponent):
        item['components'].append({'name': comp.get_name(), 'class': comp.get_class().get_name(),
                                  'transform': str(comp.get_world_transform())})
        if isinstance(comp, unreal.NiagaraComponent):
            d = item['components'][-1]
            d['system'] = str(comp.get_asset())
            for key, getter in [('WorldGridExtents', 'get_variable_vec2'), ('ProjectilePosition', 'get_variable_vec3'),
                                ('NumCellsX', 'get_variable_int'), ('NumCellsY', 'get_variable_int')]:
                d[key] = str(getattr(comp, getter)(key))
    for comp in actor.get_components_by_class(unreal.ActorComponent):
        if 'FluidNinjaCpp' not in comp.get_class().get_name():
            continue
        props = {}
        for key in ['TraceMeshComponent', 'TraceMeshPos', 'InitDone', 'DisableComponent', 'TickBlocker',
                    'DensityInput', 'VelocityInput', 'OverwritePresetDensityInput', 'OverwritePresetVelocityInput']:
            try:
                props[key] = str(comp.get_editor_property(key))
            except Exception as exc:
                props[key] = str(exc)
        item['fluid'] = props
    report['actors'].append(item)
(out / 'scene.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('PROJECTILE_CANVAS ' + report['world'])
