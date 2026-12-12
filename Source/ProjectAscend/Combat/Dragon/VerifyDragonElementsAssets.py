import unreal,json
from pathlib import Path
root='/Game/Combat/ElementalDragon/Elements/'
report={}
for name,element,pattern in [('Wind','WIND','WIND_FAN'),('Thunder','THUNDER','THUNDER_FIELD'),('Water','WATER','TIDAL_WAVE'),('Fire','FIRE','METEOR_RAIN'),('Earth','EARTH','EARTH_LINE')]:
    bp=unreal.load_asset('/Game/Blueprints/AI/Dragons/BP_Dragon_'+name)
    cdo=unreal.get_default_object(bp.generated_class())
    profile=cdo.dragon_profile
    assert profile==unreal.load_asset(root+'DA_Dragon_'+name)
    assert profile.element==getattr(unreal.AscendElement,element)
    assert cdo.get_component_by_class(unreal.AscendMeleeCombatComponent).profile==profile
    skill=profile.take_off_skill
    assert skill.pattern==getattr(unreal.AscendDragonSkillPattern,pattern)
    assert skill.material and skill.warning_seconds>=.1
    assert profile.get_editor_property('hit_reaction_material')
    affinity=cdo.get_component_by_class(unreal.AscendElementComponent)
    assert affinity.get_editor_property('initial_element')==profile.element
    assert affinity.profile==unreal.load_asset('/Game/Combat/Elements/DA_Elements')
    assert cdo.get_component_by_class(unreal.WidgetComponent).get_editor_property('widget_class')
    mesh=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
    material=mesh.get_material(0)
    assert 'RimIntensity' in [str(p) for p in unreal.MaterialEditingLibrary.get_scalar_parameter_names(material)]
    assert abs(mesh.get_editor_property('relative_rotation').pitch)<.01
    report[name]={'profile':profile.get_path_name(),'skill':skill.get_path_name(),'body':material.get_path_name(),'element_profile':affinity.profile.get_path_name()}
fire=unreal.get_default_object(unreal.load_asset('/Game/Blueprints/AI/BP_ElementalDragon').generated_class())
assert fire.dragon_profile==unreal.load_asset(root+'DA_Dragon_Fire')
report['status']='passed'
Path(unreal.Paths.project_saved_dir(),'DragonElementsAssets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('DRAGON_ELEMENTS_ASSETS_VERIFIED')
