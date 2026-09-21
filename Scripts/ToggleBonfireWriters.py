"""Isolate which NS_Bonfire writer is reaching RT_Bonfire.

    python Scripts/RunEditorPython.py Scripts/ToggleBonfireWriters.py

Action comes from Saved/BonfireToggle.txt: off-independent | off-player | off-both | on-all
"""
from pathlib import Path

import unreal

action = Path(unreal.Paths.project_saved_dir(), 'BonfireToggle.txt').read_text().strip()
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
if not world:
    unreal.log('[Toggle] no PIE world')
    raise SystemExit

# The character owns NS_Bonfire1; the placed level actor owns NS_Bonfire.
INDEPENDENT = 'NS_Bonfire'
PLAYER = 'NS_Bonfire1'


def writers():
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = component.get_asset()
            if asset and asset.get_name() in (INDEPENDENT, PLAYER):
                yield actor, component, asset.get_name()


def apply(names, enable):
    touched = []
    for actor, component, name in writers():
        if name not in names:
            continue
        if enable:
            component.activate(True)
        else:
            component.deactivate()
        touched.append('{}:{}->{}'.format(name, actor.get_name(), 'on' if enable else 'off'))
    return touched


if action == 'off-independent':
    result = apply({INDEPENDENT}, False)
elif action == 'off-player':
    result = apply({PLAYER}, False)
elif action == 'off-both':
    result = apply({INDEPENDENT, PLAYER}, False)
elif action == 'on-all':
    result = apply({INDEPENDENT, PLAYER}, True)
else:
    result = ['unknown action {}'.format(action)]

unreal.log('[Toggle] {} -> {}'.format(action, result))
