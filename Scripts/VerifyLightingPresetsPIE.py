"""Run with Saved/LightingPIEAction.txt set to begin, verify, or end."""
from pathlib import Path
import json
import time
import unreal

def verify_world(world):
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendLevelVisuals)
    assert actors
    for actor in actors:
        assert actor.time_index == 0
        for index in [1, 0, 1, 0]:
            assert actor.set_time_index(index)
            sun = actor.get_component_by_class(unreal.DirectionalLightComponent)
            sky = actor.get_component_by_class(unreal.SkyLightComponent)
            fog = actor.get_component_by_class(unreal.ExponentialHeightFogComponent)
            pp = actor.get_component_by_class(unreal.PostProcessComponent)
            preset = actor.da_list[index]
            assert sun.intensity == preset.directional_light.intensity
            assert sky.intensity == preset.sky_light.intensity
            assert not sky.get_editor_property('cast_shadows')
            assert fog.fog_density == preset.height_fog.fog_density
            assert pp.settings.auto_exposure_bias == preset.post_process.settings.auto_exposure_bias
        assert not actor.set_time_index(-1) and not actor.set_time_index(10)
        assert actor.time_index == 0
    print('LIGHTING_PIE_SWITCHING_VERIFIED', len(actors))

action = Path(unreal.Paths.project_saved_dir(), 'LightingPIEAction.txt').read_text().strip()
editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if action in ['begin', 'auto']:
    assert not editor.is_in_play_in_editor()
    editor.editor_request_begin_play()
    if action == 'auto':
        started = time.monotonic()
        callback = None
        def tick(delta):
            world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
            if not world and time.monotonic() - started < 45:
                return
            try:
                assert world, 'PIE startup timed out'
                verify_world(world)
                report = {'passed': True}
            except Exception as error:
                report = {'passed': False, 'error': str(error)}
                unreal.log_error(str(report))
            finally:
                unreal.unregister_slate_post_tick_callback(callback)
                Path(unreal.Paths.project_saved_dir(), 'LightingPIEResult.json').write_text(json.dumps(report))
                editor.editor_request_end_play()
        callback = unreal.register_slate_post_tick_callback(tick)
elif action == 'end':
    editor.editor_request_end_play()
else:
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    assert world, 'PIE world missing'
    verify_world(world)
