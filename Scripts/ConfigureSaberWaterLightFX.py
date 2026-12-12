"""Copy current fire light recipes into Water; replace only weapon trail systems."""
import unreal,json
from pathlib import Path

level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(),'End PIE before saving element assets'
folder='/Game/Combat/FX/Saber/Light/'
fire=unreal.load_asset(folder+'DA_SaberFX_Fire')
water=unreal.load_asset(folder+'DA_SaberFX_Water')
fxset=unreal.load_asset(folder+'DA_SaberFX_Light_Set')
trail=unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_WaterTrail')
assert fire and water and fxset and isinstance(trail,unreal.NiagaraSystem)
fields={
 'bursts':('template','location_offset','rotation_offset','scale','absolute_scale','attached','socket_name','attachment_target','weapon_socket_name','source_particles_local_space','max_lifetime','bind_ninja_canvas'),
 'weapon_trails':('niagara_system','socket_name','location_offset','rotation_offset','scale','tail_lifetime'),
 'canvas_parameters':('parameters','priority','hold_until_montage_ends')}
fields={k:v+('notify_color','should_fire_in_editor') for k,v in fields.items()}
def value(v):
    if isinstance(v,unreal.Object):return v.get_path_name()
    if hasattr(v,'export_text'):return v.export_text()
    if isinstance(v,(unreal.Array,list,tuple)):return [value(x) for x in v]
    return str(v)
originals=[]
entries=dict(water.cues); changed=[]
for key,source in fire.cues.items():
    if not str(key).startswith('Saber.Light0'):continue
    entry=unreal.AscendElementFXCue()
    entry.set_editor_property('mode',source.mode)
    for field in ('bursts','weapon_trails','canvas_parameters'):
        copies=[]
        for i,original in enumerate(source.get_editor_property(field)):
            # Independent instanced objects keep future water tuning out of Fire.
            copy=unreal.new_object(type(original),outer=water)
            assert copy and copy!=original
            snapshot={p:value(original.get_editor_property(p)) for p in fields[field]}
            originals.append((original,snapshot))
            for p in fields[field]:copy.set_editor_property(p,original.get_editor_property(p))
            if field=='weapon_trails':
                copy.set_editor_property('niagara_system',trail)
                changed.append(str(key))
            for p in fields[field]:
                if field=='weapon_trails' and p=='niagara_system':assert copy.get_editor_property(p)==trail
                else:assert value(copy.get_editor_property(p))==snapshot[p],(str(key),p)
            copies.append(copy)
        entry.set_editor_property(field,copies)
    entries[key]=entry
assert changed,'No weapon trail entries found'
for original,snapshot in originals:
    for p,v in snapshot.items():assert value(original.get_editor_property(p))==v,'Fire recipe was modified'
water.set_editor_property('cues',entries)
bindings=dict(fxset.elements);bindings[unreal.AscendElement.WATER]=water
fxset.set_editor_property('elements',bindings)
for asset in (water,fxset):assert unreal.EditorAssetLibrary.save_loaded_asset(asset,False)
report={'cues':len(entries),'replaced_trails':changed,'water':water.get_path_name(),'system':trail.get_path_name()}
Path(unreal.Paths.project_saved_dir(),'SaberWaterLightFX.json').write_text(json.dumps(report,indent=2),encoding='utf8')
unreal.EditorAssetLibrary.sync_browser_to_objects([water.get_path_name()])
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([water])
print('SABER_WATER_LIGHT_CONFIGURED',report)
