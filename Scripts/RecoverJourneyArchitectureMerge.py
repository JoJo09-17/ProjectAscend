"""Recover only this task's interrupted temporary merge, before rerunning prep."""
import unreal
E=unreal.EditorAssetLibrary
A=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for actor in A.get_all_level_actors():
    if actor.get_actor_label().startswith('JourneyArchitecture_MergeTemporary_'):
        assert isinstance(actor,unreal.StaticMeshActor)
        A.destroy_actor(actor)
wrong='/Game/Journey/Tianqiong/SM_SM_JourneyCottage'
dest='/Game/Journey/Tianqiong/SM_JourneyCottage'
if E.does_asset_exist(wrong):
    assert not E.does_asset_exist(dest)
    assert E.rename_asset(wrong,dest)
    mesh=unreal.load_asset(dest)
    E.set_metadata_tag(mesh,'JourneyArchitectureOwner','JourneyArchitecture.v2')
    E.set_metadata_tag(mesh,'JourneyArchitectureUp','+Z; original MedievalHouse materials and UVs retained')
    assert E.save_loaded_asset(mesh,False)
print('JOURNEY_ARCHITECTURE_MERGE_RECOVERED')
