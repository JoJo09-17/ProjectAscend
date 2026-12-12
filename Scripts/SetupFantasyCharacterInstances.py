"""Use the project's MI_Character parent for all six imported character meshes."""
import json
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_dir())
manifest=json.loads((root/'ThirdPartyAssets/AnimeGoat/manifest.json').read_text())
parent=unreal.load_asset('/Game/ArtAsset/Shaders/MaterialInstance/Character/MI_Character')
assert isinstance(parent,unreal.MaterialInstanceConstant)
edit=unreal.MaterialEditingLibrary
lib=unreal.EditorAssetLibrary
assets=unreal.AssetToolsHelpers.get_asset_tools()
assert 'BaseColor' in [str(n) for n in edit.get_texture_parameter_names(parent)]
report={'parent':parent.get_path_name(),'characters':[]}
for ch in manifest:
    folder='/Game/ArtAsset/Character/'+ch['name']
    mesh=unreal.load_asset(folder+'/Mesh/SK_'+ch['name'])
    assert isinstance(mesh,unreal.SkeletalMesh)
    definitions={m['name']:m for m in ch['materials']}
    slots=mesh.get_editor_property('materials')
    entries=[]
    for slot_index,slot in enumerate(slots):
        slot_name=str(slot.get_editor_property('material_slot_name'))
        md=definitions[slot_name]
        filename=Path(md['texture']) if md['texture'] else root/'ThirdPartyAssets/AnimeGoat'/ch['name']/('T_'+md['name'][2:]+'_Color.png')
        tex=unreal.load_asset(folder+'/Textures/'+filename.stem)
        if not tex:
            assert filename.is_file(),str(filename)
            task=unreal.AssetImportTask()
            for key,value in dict(filename=str(filename),destination_path=folder+'/Textures',destination_name=filename.stem,
                    automated=True,replace_existing=False,save=True).items():task.set_editor_property(key,value)
            assets.import_asset_tasks([task])
            tex=unreal.load_asset(folder+'/Textures/'+filename.stem)
        assert isinstance(tex,unreal.Texture2D)
        instance_name='MI_'+md['name'][2:]
        instance=unreal.load_asset(folder+'/Materials/'+instance_name)
        if not instance:
            instance=assets.create_asset(instance_name,folder+'/Materials',unreal.MaterialInstanceConstant,
                                         unreal.MaterialInstanceConstantFactoryNew())
        assert isinstance(instance,unreal.MaterialInstanceConstant)
        edit.set_material_instance_parent(instance,parent)
        edit.set_material_instance_texture_parameter_value(instance,'BaseColor',tex)
        # Preserve the imported clothing/hair's two-sided rendering without editing the parent.
        overrides=instance.get_editor_property('base_property_overrides')
        overrides.set_editor_property('override_two_sided',True)
        overrides.set_editor_property('two_sided',True)
        instance.set_editor_property('base_property_overrides',overrides)
        edit.update_material_instance(instance)
        assert lib.save_loaded_asset(instance,False)
        previous=slot.get_editor_property('material_interface')
        slot.set_editor_property('material_interface',instance)
        slots[slot_index]=slot
        assert instance.get_editor_property('parent')==parent
        assert edit.get_material_instance_texture_parameter_value(instance,'BaseColor')==tex
        entries.append({'slot':slot_name,'previous':previous.get_path_name() if previous else None,
                        'instance':instance.get_path_name(),'base_color':tex.get_path_name()})
    mesh.set_editor_property('materials',slots)
    assert lib.save_loaded_asset(mesh,False)
    report['characters'].append({'name':ch['name'],'mesh':mesh.get_path_name(),'slots':entries})
report['status']='complete'
(root/'Saved/FantasyCharacterInstancesReport.json').write_text(json.dumps(report,indent=2))
unreal.EditorAssetLibrary.sync_browser_to_objects([c['mesh'] for c in report['characters']])
print('FANTASY_INSTANCES_COMPLETE '+str(sum(len(c['slots']) for c in report['characters'])))
