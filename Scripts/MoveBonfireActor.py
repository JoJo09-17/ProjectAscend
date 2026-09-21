"""Move the placed NS_Bonfire NiagaraActor so its write can be told apart from the character's.

    python Scripts/RunEditorPython.py Scripts/MoveBonfireActor.py
"""
import unreal

TARGET_ASSET = 'NS_Bonfire'
DELTA = unreal.Vector(0.0, 0.0, 300.0)

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
if not world:
    unreal.log('[Move] no PIE world')
else:
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.NiagaraComponent):
            asset = component.get_asset()
            if not asset or asset.get_name() != TARGET_ASSET:
                continue
            before = actor.get_actor_location()
            actor.set_actor_location(before + DELTA, False, True)
            unreal.log('[Move] {} moved {} -> {}'.format(
                actor.get_name(),
                [round(v, 1) for v in before.to_tuple()],
                [round(v, 1) for v in (before + DELTA).to_tuple()]))
unreal.log('[Move] DONE')
