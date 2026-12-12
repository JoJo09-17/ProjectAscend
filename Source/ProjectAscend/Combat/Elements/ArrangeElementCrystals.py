"""Move only the five owned crystal instances away from the nearby travel portal."""
import unreal
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=='DevelopmentMap'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
crystals=[a for a in actors.get_all_level_actors() if isinstance(a,unreal.AscendElementCrystal)]
assert len(crystals)==5
for crystal in crystals:
    p=crystal.get_actor_location()
    p.x=-260
    hit=unreal.SystemLibrary.line_trace_single(world,p+unreal.Vector(0,0,500),p-unreal.Vector(0,0,1000),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,crystals,unreal.DrawDebugTrace.NONE,True).to_tuple()
    assert hit[0]
    p.z=hit[5].z+2
    crystal.modify()
    crystal.set_actor_location(p,False,True)
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
print('CRYSTALS_REPOSITIONED',[(a.get_actor_label(),str(a.get_actor_location())) for a in crystals])
