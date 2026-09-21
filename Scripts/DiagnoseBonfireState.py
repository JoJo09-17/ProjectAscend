"""Compare the live state of the two NS_Bonfire systems, to find why one writes and one does not.

    python Scripts/RunEditorPython.py Scripts/DiagnoseBonfireState.py
"""
import json
from pathlib import Path

import unreal

TARGETS = ('NS_Bonfire', 'NS_Bonfire1')

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
report = {}
if not world:
    report['error'] = 'no PIE world'
else:
    entries = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = component.get_asset()
            if not asset or asset.get_name() not in TARGETS:
                continue
            entry = {
                'asset': asset.get_name(),
                'actor': actor.get_name(),
                'actor_class': actor.get_class().get_name(),
                'component': component.get_name(),
                'active': component.is_active(),
                'visible': component.is_visible(),
                'tick_enabled': component.is_component_tick_enabled(),
                'desired_age': component.get_desired_age(),
                'world_location': [round(v, 1) for v in component.get_world_location().to_tuple()],
                'relative_scale': round(component.get_editor_property('relative_scale3d').x, 3),
                'emitter_count': unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(asset),
                'variable_names': [str(n) for n in
                                   unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(asset)],
            }
            entries.append(entry)
    report['components'] = entries

    # Which component hands RT_Bonfire to the capture? The character's fluid component is a suspect.
    fluid = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.ActorComponent):
            class_name = component.get_class().get_name()
            if 'Fluid' not in class_name:
                continue
            entry = {'actor': actor.get_name(), 'class': class_name}
            for prop in ('input_render_target', 'rgb_input_render_target', 'input_materials'):
                try:
                    entry[prop] = str(component.get_editor_property(prop))
                except Exception as error:
                    entry[prop] = 'ERR {}'.format(type(error).__name__)
            fluid.append(entry)
    report['fluid_components'] = fluid

Path(unreal.Paths.project_saved_dir(), 'BonfireState.json').write_text(json.dumps(report, indent=2))
unreal.log('BONFIRE_STATE ' + json.dumps(report))
