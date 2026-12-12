"""Time the two DevelopmentMap instances independently with Niagara GPU timestamps."""
import json
from pathlib import Path
import time
import traceback
import unreal as u

editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not editor.get_game_world() and 'DevelopmentMap.' in editor.get_editor_world().get_path_name()
settings = u.get_default_object(u.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old_throttle = settings.get_editor_property('bThrottleCPUWhenNotForeground')
settings.set_editor_property('bThrottleCPUWhenNotForeground', False)
output = Path(u.Paths.project_saved_dir(), 'FlipCouplingAB', 'GPUTimings.json')
output.parent.mkdir(exist_ok=True, parents=True)
deadline = time.monotonic() + 90
lanes = []


def tick(_):
    try:
        assert time.monotonic() < deadline, 'No GPU timing results'
        world = editor.get_game_world()
        if not world or u.GameplayStatics.get_time_seconds(world) < 0.5:
            return
        if not lanes:
            found = u.GameplayStatics.get_all_actors_of_class(world, u.AscendFlipCouplingProbe)
            assert len(found) == 2
            lanes.extend(sorted(found, key=lambda a:a.get_editor_property('velocity_feedback')))
            for actor in lanes:
                actor.set_capture_timings(True)
        if min(a.get_editor_property('profiled_frames') for a in lanes) < 120:
            return
        report = {}
        for label, actor in zip(['A','B'],lanes):
            actor.set_capture_timings(False)
            count = actor.get_editor_property('profiled_frames')
            stages = actor.get_editor_property('stage_microseconds')
            report[label] = dict(frames=count, mean_ms_per_frame={str(name):duration/count/1000 for name,duration in stages.items()})
    except Exception:
        report = dict(error=traceback.format_exc())
    output.write_text(json.dumps(report, indent=2),encoding='utf8')
    u.unregister_slate_post_tick_callback(u._coupling_profiler)
    settings.set_editor_property('bThrottleCPUWhenNotForeground',old_throttle)
    level.editor_request_end_play()

u._coupling_profiler=u.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
