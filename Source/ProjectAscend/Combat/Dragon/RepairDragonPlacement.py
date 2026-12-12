"""Repair embedded placed capsules without resetting authored combat tuning."""
import unreal
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
pawns=[a for a in actors if isinstance(a,unreal.Pawn)]
for actor in actors:
    if not isinstance(actor,unreal.AscendElementalDragon): continue
    p=actor.get_actor_location()
    hit=unreal.SystemLibrary.line_trace_single(actor,p+unreal.Vector(0,0,300),p-unreal.Vector(0,0,500),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,pawns,unreal.DrawDebugTrace.NONE,True).to_tuple()
    half=actor.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
    if hit[0] and hit[7].z>.7 and p.z-half<hit[5].z:
        actor.modify()
        actor.set_actor_location(unreal.Vector(p.x,p.y,hit[5].z+half+2),False,True)
        unreal.log('DRAGON_PLACEMENT_FIXED '+str(actor.get_actor_location()))
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
