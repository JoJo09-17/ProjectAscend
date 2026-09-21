import unreal, json
from pathlib import Path
rows=[]
for path in ['/Game/ArtAsset/Animations/Sword_Animations/Demo/Mannequin_UE4/Character/Mesh/SK_Mannequin', '/Game/ArtAsset/Animations/Sword_Animations/Demo/Mannequins/Character/Meshes/SKM_Manny', '/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Meshes/SKM_Manny', '/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequin_UE4/Meshes/SK_Mannequin']:
    mesh=unreal.load_asset(path)
    entries=[]
    for item in unreal.AscendMeleeEditorLibrary.get_preview_weapon_attachments(mesh):
        t=item.offset
        entries.append({'mesh':(item.static_mesh or item.skeletal_mesh).get_path_name(),'bone':str(item.bone),'location':[t.translation.x,t.translation.y,t.translation.z],'rotation':[t.rotation.rotator().pitch,t.rotation.rotator().yaw,t.rotation.rotator().roll],'scale':[t.scale3d.x,t.scale3d.y,t.scale3d.z]})
    rows.append({'source':path,'attachments':entries})
Path(unreal.Paths.project_saved_dir(),'PackWeaponAttachments.json').write_text(json.dumps(rows,indent=2))
unreal.log('PACK_WEAPONS_INSPECTED')
