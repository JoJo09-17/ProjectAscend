"""Run in DevelopmentMap. Compare matching particle IDs before and after emission stops."""
import json
from pathlib import Path
import time
import traceback
import unreal as u

level = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
assert 'DevelopmentMap.' in editor.get_editor_world().get_path_name()
assert not editor.get_game_world()
destination = Path(u.Paths.project_saved_dir(), 'FlipCouplingAB', 'DevelopmentMapSolver.json')
destination.parent.mkdir(parents=True, exist_ok=True)
frames = []
started = time.monotonic()
settings = u.get_default_object(u.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
original_throttle = settings.get_editor_property('bThrottleCPUWhenNotForeground')
settings.set_editor_property('bThrottleCPUWhenNotForeground', False)


def read_lane(actor):
    texture = actor.get_editor_property('particle_samples')
    pixels = u.RenderingLibrary.read_render_target_raw(actor, texture, normalize=False)
    assert len(pixels) == 4096, (len(pixels), texture.size_x, texture.size_y)
    return {int(meta.g): [state.r, state.g, state.b, state.a, meta.r, meta.b]
            for state, meta in zip(pixels[:2048], pixels[2048:]) if meta.a > 0.5}


def sample(_):
    try:
        assert time.monotonic() - started < 90, 'timed out waiting for paired GPU samples'
        world = editor.get_game_world()
        if not world:
            return
        actors = sorted(u.GameplayStatics.get_all_actors_of_class(world, u.AscendFlipCouplingProbe),
                        key=lambda a: a.get_editor_property('velocity_feedback'))
        if len(actors) != 2 or not all(a.get_editor_property('particle_samples') for a in actors):
            return
        elapsed = u.GameplayStatics.get_time_seconds(world) % 3
        if len(frames) == 0 and not 0.5 <= elapsed < 0.83:
            return
        if len(frames) == 1 and not .95 <= elapsed < 1.1:
            return
        if len(frames) == 2 and not 1.16 <= elapsed < 1.28:
            return
        a, b = map(read_lane, actors)
        ids = a.keys() & b.keys()
        if not ids:
            return
        assert a.keys() == b.keys(), (len(a),len(b))
        surface_peaks = []
        for actor in actors:
            field = actor.get_editor_property('surface_field')
            values = u.RenderingLibrary.read_render_target_raw(actor, field, normalize=False)
            surface_peaks.append(max(v.b for v in values))
        assert min(surface_peaks) > 0, ('empty solver field', surface_peaks)
        moving = sum(abs(a[i][2]-b[i][2])+abs(a[i][3]-b[i][3]) > .1 for i in ids)
        def crossed(lane):
            return sum((lane[i][0] if i%2==0 else -lane[i][0]) > 0 for i in ids)
        frames.append(dict(time=elapsed, count=len(ids), surface_mass_peaks=surface_peaks, different_velocity=moving,
                           crossed_A=crossed(a), crossed_B=crossed(b),
                           max_grid_delta=max(b[i][5] for i in ids), samples_A=a, samples_B=b))
        if len(frames) < 3:
            return
        assert moving and frames[-1]['max_grid_delta'] > 0, 'no measurable feedback'
        previous = frames[-2]
        assert previous['samples_B'].keys() == b.keys(), 'extra particles after emission stopped'
        advanced = sum(abs(b[i][0]-previous['samples_B'][i][0])+abs(b[i][1]-previous['samples_B'][i][1]) > .1 for i in ids)
        assert advanced, 'source particles froze after emission stopped'
        result = dict(passed=True, advanced_after_stop=advanced, frames=frames)
    except Exception:
        result = dict(passed=False, error=traceback.format_exc(), frames=frames)
    destination.write_text(json.dumps(result),encoding='utf8')
    u.unregister_slate_post_tick_callback(u._coupling_callback)
    settings.set_editor_property('bThrottleCPUWhenNotForeground', original_throttle)
    level.editor_request_end_play()

u._coupling_callback = u.register_slate_post_tick_callback(sample)
level.editor_request_begin_play()






