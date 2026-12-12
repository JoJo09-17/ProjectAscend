"""Capture authored character settings before component migration; never overwrite the baseline."""
import unreal,json
from pathlib import Path

out=Path(unreal.Paths.project_saved_dir(),'CharacterConfigBefore.json')
assert not out.exists(),'Baseline already exists; do not overwrite it'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
impulse_fields=['shake_duration','shake_location_amplitude','shake_rotation_amplitude','shake_frequency','shake_falloff','kick_amplitude','kick_rotation','rumble_intensity','rumble_duration','rumble_left_large','rumble_left_small','rumble_right_large','rumble_right_small']
def value(v):
    if v is None or isinstance(v,(bool,int,float,str)):return v
    if isinstance(v,unreal.Object):return v.get_path_name()
    return str(v)
def fields(obj,names):return {n:value(obj.get_editor_property(n)) for n in names}
def capture(a):
    e=a.get_component_by_class(unreal.AscendElementComponent)
    energy=a.get_component_by_class(unreal.AscendEnergyComponent)
    f=a.get_component_by_class(unreal.AscendCombatFeedbackComponent)
    m=a.get_component_by_class(unreal.AscendMeleeCombatComponent)
    w=a.get_component_by_class(unreal.AscendCharacterWindComponent)
    data={'class':a.get_class().get_path_name(),'actor':fields(a,['ability_set','default_attributes']),
          'death_tag':str(a.get_editor_property('death_ability_tag').get_editor_property('tag_name')),
          'combat_profile':value(m.get_editor_property('profile')),
          'element_profile':value(e.get_editor_property('profile')),'initial_element':e.get_editor_property('initial_element').name,
          'energy':fields(energy,['energy_profile','drops_energy_on_death','can_absorb_energy']),
          'wind_profile':value(w.get_editor_property('profile')),
          'feedback':fields(f,['camera_shake_scale','rumble_scale']),
          'impulses':{n:fields(f.get_editor_property(n),impulse_fields) for n in ['hit_landed','finisher_hit_landed','damage_taken','death']},
          'movement':fields(a.get_component_by_class(unreal.CharacterMovementComponent),['max_walk_speed','max_acceleration','braking_deceleration_walking','ground_friction','jump_z_velocity','air_control'])}
    if isinstance(a,unreal.AscendPlayerCharacter):
        data['player']=fields(a,['smooth_camera_follow','camera_follow_speed','camera_follow_max_distance','imc_default'])
        data['player3c_profile']=value(a.get_component_by_class(unreal.AscendPlayer3CComponent).get_editor_property('profile'))
        data['camera']=fields(a.get_component_by_class(unreal.CameraComponent),['field_of_view'])
        data['boom']=fields(a.get_component_by_class(unreal.SpringArmComponent),['target_arm_length','do_collision_test'])
    if isinstance(a,unreal.AscendElementalDragon):data['dragon_profile']=value(a.get_editor_property('dragon_profile'))
    if hasattr(unreal,'AscendElementalEmissary') and isinstance(a,unreal.AscendElementalEmissary):data['emissary_profile']=value(a.get_editor_property('emissary_profile'))
    return data
result={'blueprints':{},'maps':{}}
for path in unreal.EditorAssetLibrary.list_assets('/Game/Blueprints',True,False):
    if '/BP_' not in path:continue
    cls=unreal.EditorAssetLibrary.load_blueprint_class(path)
    if cls:
        cdo=unreal.get_default_object(cls)
        if isinstance(cdo,unreal.AscendCharacterBase):result['blueprints'][path]=capture(cdo)
editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
original=editor.get_editor_world().get_path_name().split('.')[0]
for path in ['/Game/Maps/DevelopmentMap','/Game/Maps/StarterMap','/Game/Maps/SkyCity/L_SkyCity']:
    if original!=path or editor.get_editor_world().get_path_name().split('.')[0]!=path:
        assert unreal.EditorLoadingAndSavingUtils.load_map(path)
    result['maps'][path]={a.get_name():capture(a) for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a,unreal.AscendCharacterBase)}
assert unreal.EditorLoadingAndSavingUtils.load_map(original)
out.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
print('CHARACTER_CONFIG_BASELINE',len(result['blueprints']),{k:len(v) for k,v in result['maps'].items()},str(out))
