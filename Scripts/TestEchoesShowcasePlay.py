import unreal,time,json
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve();out=root/'Saved/EchoesMaps'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert editor.get_editor_world().get_name()=='L_Echoes_AssetShowcase'
assert not levels.is_in_play_in_editor()
started=time.monotonic();callback=None
def tick(dt):
    if time.monotonic()-started<4:return
    try:
        w=editor.get_game_world();assert w,'No PIE world'
        pc=unreal.GameplayStatics.get_player_controller(w,0);assert pc
        pawn=unreal.GameplayStatics.get_player_pawn(w,0);assert isinstance(pawn,unreal.DefaultPawn),str(pawn)
        sounds=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.AmbientSound)
        assert len(sounds)==8
        states=[{'name':a.get_name(),'playing':a.audio_component.is_playing(),'loop':a.audio_component.sound.get_editor_property('looping')} for a in sounds]
        assert all(s['playing'] and s['loop'] for s in states),states
        result={'pawn_class':pawn.get_class().get_name(),'player_location':str(pawn.get_actor_location()),'audio_stations':states,'passed':True}
        (out/'play_validation.json').write_text(json.dumps(result,indent=2))
        unreal.log('ECHOES_PLAY_VALIDATION_PASSED')
    except Exception as exc:
        (out/'play_validation.json').write_text(json.dumps({'passed':False,'error':str(exc)},indent=2))
        unreal.log_error(str(exc))
    finally:
        unreal.unregister_slate_post_tick_callback(callback);levels.editor_request_end_play()
callback=unreal.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
