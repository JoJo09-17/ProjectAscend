"""Author Thunder from the converted Trail 019 Cascade ribbon and particle system."""
import unreal,sys,json
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
from SaberElementFXConfig import FIELDS,snapshot
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assets=unreal.EditorAssetLibrary
folder='/Game/Combat/FX/Saber/Light/'
fxset=unreal.load_asset(folder+'DA_SaberFX_Light_Set')
neutral=unreal.load_asset(folder+'DA_SaberFX_None')
profile=unreal.load_asset(folder+'DA_SaberFX_Thunder')
assert fxset and neutral and profile
others=[unreal.load_asset(folder+'DA_SaberFX_'+name) for name in ('None','Fire','Water','Wind')]
before=[{str(k):snapshot(v) for k,v in p.cues.items()} for p in others]
material_path='/Game/ArtAsset/VFX/Niagara/Katana/MI_Katana_ThunderTrail'
material=unreal.load_asset(material_path)
if not material:
    factory=unreal.MaterialInstanceConstantFactoryNew()
    material=unreal.AssetToolsHelpers.get_asset_tools().create_asset('MI_Katana_ThunderTrail','/Game/ArtAsset/VFX/Niagara/Katana',unreal.MaterialInstanceConstant,factory)
material.modify()
source=unreal.load_asset('/Game/TrailMaster/Material/MaterialInstance/Trail/MI_Trail_019')
unreal.MaterialEditingLibrary.set_material_instance_parent(material,source)
# Inherit Trail 019's authored lightning palette along with its textures.
unreal.MaterialEditingLibrary.update_material_instance(material)
assert assets.save_loaded_asset(material,False)
system_path='/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_ThunderTrail019'
system=unreal.load_asset(system_path)
if not system:system=assets.duplicate_asset('/Game/TrailMaster/Particle/Trail/Trail_011-020/Trail_019/P_Trail_019_Converted',system_path)
assert system
particle_path='/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_ThunderParticles019'
particles=unreal.load_asset(particle_path)
if not particles:particles=assets.duplicate_asset('/Game/TrailMaster/Particle/Trail/Trail_011-020/Trail_019/P_Particle_019_Converted',particle_path)
assert particles
assert unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(particles)==unreal.AscendEnergyEditorLibrary.get_niagara_emitter_count(unreal.load_asset('/Game/TrailMaster/Particle/Trail/Trail_011-020/Trail_019/P_Particle_019_Converted'))
# The Niagara component follows weapon Socket_4; skeletal sampling would overwrite that origin.
assert unreal.AscendEnergyEditorLibrary.use_component_origin_for_mesh_location(particles)>0
context=unreal.FXConverterUtilitiesLibrary.create_system_conversion_context(particles)
context.finalize();context.cleanup()
assert assets.save_loaded_asset(particles,False)
renderers=[r for r in unreal.ObjectIterator(unreal.NiagaraRibbonRendererProperties) if r.get_path_name().startswith(system.get_path_name()+':')]
assert renderers
for renderer in renderers:
    renderer.modify()
    renderer.set_editor_property('material',material)
assert unreal.AscendMeleeEditorLibrary.fix_blade_ribbon_facing(system)>0
context=unreal.FXConverterUtilitiesLibrary.create_system_conversion_context(system)
context.finalize();context.cleanup()
assert assets.save_loaded_asset(system,False)
entries={};trails=0
for key,reference in neutral.cues.items():
    cue=unreal.AscendElementFXCue()
    cue.set_editor_property('mode',unreal.AscendFXOverride.REPLACE)
    copies=[]
    for original in reference.weapon_trails:
        for effect in (system,particles):
            if effect==particles and any(n.get_editor_property('niagara_system')==particles for n in copies):continue
            copy=unreal.new_object(type(original),outer=profile)
            for field in FIELDS['weapon_trails']:copy.set_editor_property(field,original.get_editor_property(field))
            copy.set_editor_property('niagara_system',effect)
            if effect==particles:
                copy.set_editor_property('socket_name','Socket_4')
                copy.set_editor_property('location_offset',unreal.Vector())
                copy.set_editor_property('rotation_offset',unreal.Rotator())
            copies.append(copy);trails+=1
    cue.set_editor_property('weapon_trails',copies)
    bursts=[]
    for original in others[1].cues[key].bursts:
        copy=unreal.new_object(type(original),outer=profile)
        for field in FIELDS['bursts']:copy.set_editor_property(field,original.get_editor_property(field))
        copy.set_editor_property('template',particles)
        copy.set_editor_property('bind_ninja_canvas',False)
        copy.set_editor_property('attachment_target',unreal.AscendNinjaAttachmentTarget.PRIMARY_WEAPON)
        copy.set_editor_property('weapon_socket_name','Socket_4')
        copy.set_editor_property('attached',True)
        copy.set_editor_property('location_offset',unreal.Vector())
        copy.set_editor_property('rotation_offset',unreal.Rotator())
        bursts.append(copy)
    cue.set_editor_property('bursts',bursts)
    entries[key]=cue
assert trails
profile.set_editor_property('cues',entries)
mapping=dict(fxset.elements);mapping[unreal.AscendElement.THUNDER]=profile
fxset.set_editor_property('elements',mapping)
for a in (profile,fxset):assert assets.save_loaded_asset(a,False)
for p,previous in zip(others,before):assert {str(k):snapshot(v) for k,v in p.cues.items()}==previous
assert all(not c.canvas_parameters and all(not b.get_editor_property('bind_ninja_canvas') for b in c.bursts) for c in profile.cues.values())
assert all(t.get_editor_property('niagara_system') in (system,particles) for c in profile.cues.values() for t in c.weapon_trails)
assert material.get_editor_property('parent')==source
report=dict(cues=len(entries),window_effects=trails,bursts=sum(len(c.bursts) for c in entries.values()),profile=profile.get_path_name(),system=system.get_path_name(),particles=particles.get_path_name(),material=material.get_path_name())
Path(unreal.Paths.project_saved_dir(),'SaberThunderTrail.json').write_text(json.dumps(report,indent=2),encoding='utf8')
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([profile,system])
print('SABER_THUNDER_TRAIL_CONFIGURED',report)

