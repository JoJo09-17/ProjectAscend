"""Check skill response overrides and cancellation without spawning motion sources."""
import os
from pathlib import Path
import sys
import time

project = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(project.parent / 'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()
connected = False


def run(source):
    result = remote.run_command(source, raise_on_failure=True)
    output = '\n'.join(item.get('output', '') for item in result.get('output', []))
    print(output.strip())
    return output


try:
    deadline = time.monotonic() + 60
    nodes = []
    while time.monotonic() < deadline:
        nodes = [node for node in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(node.get('project_root', ''))) == os.path.normcase(str(project))]
        if nodes:
            break
        time.sleep(.2)
    assert len(nodes) == 1, f'Expected one project editor, found {len(nodes)}'
    remote.open_command_connection(nodes[0]['node_id'])
    connected = True
    run('''
import unreal
assert not unreal.EditorLevelLibrary.get_pie_worlds(False)
performance_settings = unreal.get_default_object(unreal.load_class(None, '/Script/UnrealEd.EditorPerformanceSettings'))
old_background_throttle = performance_settings.get_editor_property('bThrottleCPUWhenNotForeground')
performance_settings.set_editor_property('bThrottleCPUWhenNotForeground', False)
unreal.EditorLevelLibrary.editor_play_simulate()
print('CHAR_WIND_PIE_START')
''')
    time.sleep(3)
    run('''
import unreal
worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
assert len(worlds) == 1, worlds
heroes = unreal.GameplayStatics.get_all_actors_of_class(worlds[0], unreal.AscendPlayerCharacter)
assert heroes, 'No AscendPlayerCharacter in PIE world'
hero = heroes[0]
wind = hero.get_component_by_class(unreal.AscendCharacterWindComponent)
assert wind and wind.get_editor_property('profile'), 'Player wind DA is not loaded in PIE'
assert wind.get_active_wind_count() == 0
assert wind.get_motion_source_count() == 1
source_names = {m.get_name() for m in hero.get_components_by_class(unreal.AscendWindMotorComponent)}
assert len(source_names) == 1
fields = unreal.GameplayStatics.get_all_actors_of_class(worlds[0], unreal.AscendWindFieldActor)
assert len(fields) == 1, fields
print('CHAR_WIND_PIE_PLAYER', hero.get_name())
''')
    for name, expected in [
        ('AM_Manny_Saber_KatanaV02_Light01_01', 'DA_WindSaberSlash'),
        ('AM_Manny_Saber_KatanaV02_Heavy_04', 'DA_WindSaberHeavyBurst'),
    ]:
        run(f'''
import unreal
world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
hero = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendPlayerCharacter)[0]
montage = unreal.load_asset('/Game/Combat/Melee/Montages/{name}')
assert hero.play_anim_montage(montage, 0.25) > 0, '{name} did not play'
print('CHAR_WIND_PIE_MONTAGE', montage.get_name())
''')
        active = False
        for _ in range(40):
            time.sleep(.15)
            state = run('''
import unreal
world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
hero = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendPlayerCharacter)[0]
wind = hero.get_component_by_class(unreal.AscendCharacterWindComponent)
motors = hero.get_components_by_class(unreal.AscendWindMotorComponent)
assert {m.get_name() for m in motors} == source_names, 'Montage created/replaced motion sources'
field_actor = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendWindFieldActor)[0]
field = field_actor.get_editor_property('field')
print('CHAR_WIND_PIE_STATE', wind.get_active_wind_count(),
      [motor.get_editor_property('profile').get_name() for motor in motors if motor.get_editor_property('profile')],
      'FIELD_MOTORS', field.get_last_motor_count())
''')
            if expected in state and 'CHAR_WIND_PIE_STATE 1' in state and 'FIELD_MOTORS 0' not in state:
                active = True
                break
        assert active, f'{name} did not register {expected} during its notify window'
        run(f'''
import unreal
world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
hero = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendPlayerCharacter)[0]
hero.stop_anim_montage(unreal.load_asset('/Game/Combat/Melee/Montages/{name}'))
print('CHAR_WIND_PIE_STOP', hero.get_name())
''')
        time.sleep(.3)
        run('''
import unreal
world = unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
hero = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendPlayerCharacter)[0]
wind = hero.get_component_by_class(unreal.AscendCharacterWindComponent)
assert wind.get_active_wind_count() == 0, 'Interrupted montage left a skill response override active'
assert {m.get_name() for m in hero.get_components_by_class(unreal.AscendWindMotorComponent)} == source_names
assert all(m.get_editor_property('profile').get_name() == 'DA_CharacterMotionResponse'
           for m in hero.get_components_by_class(unreal.AscendWindMotorComponent)), 'Stale skill override after cancel'
print('CHAR_WIND_PIE_CANCEL_OK')
''')
    print('CHARACTER_WIND_PIE_VERIFIED')
finally:
    try:
        if connected:
            run('''
import unreal
unreal.EditorLevelLibrary.editor_end_play()
performance_settings.set_editor_property('bThrottleCPUWhenNotForeground', old_background_throttle)
print('CHAR_WIND_PIE_END')
''')
    finally:
        remote.stop()
