import unreal,json,re
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve()
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
overrides=json.loads((root/'ThirdPartyAssets/EchoesDemo/Showcase/showcase_material_overrides.json').read_text())['overrides']
for name in ('L_Echoes_Forest_Prologue_02','L_Echoes_AssetShowcase'):
    path='/Game/ArtAsset/EchoesDemo/Maps/'+name;assert levels.load_level(path)
    for a in actors.get_all_level_actors():
        label=a.get_actor_label()
        if label=='Preview_Sun':a.set_actor_rotation(unreal.Rotator(pitch=-48,yaw=35 if 'Forest' in name else -35,roll=0),False)
        if label=='Preview_Sky':
            c=a.light_component;c.set_editor_property('real_time_capture',False)
            c.set_editor_property('source_type',unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
            c.set_editor_property('cubemap',unreal.load_asset('/Engine/MapTemplates/Sky/DaylightAmbientCubemap'))
            c.set_intensity(1)
        if isinstance(a,unreal.TextRenderActor):a.set_actor_rotation(unreal.Rotator(pitch=0,yaw=-90,roll=0),False)
        if 'Showcase' in name and label in overrides:
            obj=a.static_mesh_component.static_mesh
            for i,slot in enumerate(obj.get_editor_property('static_materials')):
                match=re.search(r'Slot_(\d+)',str(slot.get_editor_property('imported_material_slot_name')))
                si=int(match.group(1)) if match else i
                mat=unreal.load_asset(overrides[label]['material_assets'][si]);assert mat
                a.static_mesh_component.set_material(i,mat)
    assert unreal.EditorLoadingAndSavingUtils.save_map(editor.get_editor_world(),path)
unreal.log('ECHOES_MAP_POLISH_SAVED')
