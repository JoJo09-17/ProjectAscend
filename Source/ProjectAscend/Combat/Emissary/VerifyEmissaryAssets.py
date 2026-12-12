import unreal,json,math
from pathlib import Path
root='/Game/Combat/ElementalEmissary'
source='/Game/ArtAsset/Character/Monster/T2/EarthElemental/Animations/EarthElemental_Anim_'
report={'variants':{},'locomotion':{},'spell_seams':{}}
for name,element,count in [('Wind',unreal.AscendElement.WIND,3),('Thunder',unreal.AscendElement.THUNDER,1),('Water',unreal.AscendElement.WATER,1),('Fire',unreal.AscendElement.FIRE,1),('Earth',unreal.AscendElement.EARTH,1)]:
    bp=unreal.load_asset('/Game/Blueprints/AI/Emissaries/BP_Emissary_'+name);assert bp
    cdo=unreal.get_default_object(bp.generated_class());p=cdo.emissary_profile
    assert p.element==element and len(p.attacks)==3
    assert cdo.get_component_by_class(unreal.AscendMeleeCombatComponent).profile==p
    assert cdo.get_component_by_class(unreal.AscendElementComponent).initial_element==element
    assert cdo.get_component_by_class(unreal.AscendElementComponent).profile==unreal.load_asset('/Game/Combat/Elements/DA_Elements')
    assert p.get_editor_property('hit_reaction_material')==unreal.load_asset('/Game/Materials/DA_HitReact_Enemy')
    assert cdo.get_component_by_class(unreal.WidgetComponent).get_editor_property('widget_class')
    assert cdo.get_editor_property('ability_set') and cdo.get_component_by_class(unreal.AscendEnergyComponent).get_editor_property('drops_energy_on_death')
    mesh=cdo.get_component_by_class(unreal.SkeletalMeshComponent);r=mesh.get_editor_property('relative_rotation')
    assert abs(r.pitch)<.01 and abs(r.roll)<.01 and abs(r.yaw+90)<.01
    material=mesh.get_material(0)
    assert 'RimIntensity' in [str(x) for x in unreal.MaterialEditingLibrary.get_scalar_parameter_names(material)]
    assert 'RimColor' in [str(x) for x in unreal.MaterialEditingLibrary.get_vector_parameter_names(material)]
    spell=p.attacks[2];assert spell.get_editor_property('spell') and spell.fan_count==count
    number={'Wind':'15','Thunder':'02','Water':'08','Fire':'06','Earth':'11'}[name]
    fx=spell.shot.projectile_profile.flight_niagara
    assert fx and fx.get_name()==f'NS_Projectile_{number}_Lvl_1' and not spell.shot.projectile_profile.mesh
    for a in p.attacks:assert a.montage and unreal.AscendMeleeEditorLibrary.get_montage_slot(a.montage)=='EmissarySlot'
    report['variants'][name]={'profile':p.get_path_name(),'material':material.get_path_name(),'spell_length':spell.montage.get_play_length(),'projectile_radius':spell.shot.projectile_radius,'projectile_speed':spell.shot.projectile_speed}
opts=unreal.AnimPoseEvaluationOptions();opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.RAW)
bones=['Origin','Root','HipLower','HipUpper']
def poses(seq,time):
    p=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,time,opts)
    return {b:unreal.AnimPoseExtensions.get_bone_pose(p,b,unreal.AnimPoseSpaces.WORLD) for b in bones}
for clip in ['idle','walk','run']:
    seq=unreal.load_asset(source+clip)
    samples=[poses(seq,seq.get_play_length()*i/16) for i in range(17)]
    stats={}
    for bone in bones:
        v=[p[bone].translation for p in samples]
        seam=(v[-1]-v[0]).length()
        span=max(max(getattr(t,axis) for t in v)-min(getattr(t,axis) for t in v) for axis in ['x','y'])
        assert seam<1.,(clip,bone,'loop discontinuity',seam)
        assert span<25.,(clip,bone,'body travels outside capsule',span)
        stats[bone]={'loop_delta_cm':seam,'horizontal_span_cm':span}
    report['locomotion'][clip]=stats
for a,b in [('SpellReady','Spell'),('Spell','SpellChannel')]:
    first=unreal.load_asset(source+a);second=unreal.load_asset(source+b)
    end=poses(first,first.get_play_length());start=poses(second,0.)
    delta={bone:(end[bone].translation-start[bone].translation).length() for bone in bones}
    assert max(delta.values())<1.,(a,b,delta)
    report['spell_seams'][a+' -> '+b]=delta
report['status']='passed'
Path(unreal.Paths.project_saved_dir(),'EmissaryAssets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('EMISSARY_ASSETS_VERIFIED')
