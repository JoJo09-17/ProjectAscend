"""Create editable elemental variants without resetting existing melee/flight tuning."""
import unreal
ROOT='/Game/Combat/ElementalDragon'
SOURCE='/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon'
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()

def load(path):
    a=unreal.load_asset(path)
    assert a,path
    return a
def save(a): assert lib.save_loaded_asset(a,only_if_is_dirty=False)
def duplicate(source,path):
    return load(path) if lib.does_asset_exist(path) else lib.duplicate_asset(source.get_path_name(),path)
def data(name,cls):
    path=ROOT+'/Elements/'+name
    if lib.does_asset_exist(path): return load(path)
    f=unreal.DataAssetFactory(); f.set_editor_property('data_asset_class',cls)
    return tools.create_asset(name,ROOT+'/Elements',cls,f)
def set_all(obj,values):
    for k,v in values.items(): obj.set_editor_property(k,v)
def bind_element(actor,profile):
    component=actor.get_component_by_class(unreal.AscendElementComponent)
    assert component
    component.set_editor_property('initial_element',profile.get_editor_property('element'))
    if lib.does_asset_exist('/Game/Combat/Elements/DA_Elements'):
        component.set_editor_property('profile',load('/Game/Combat/Elements/DA_Elements'))
def montage(name,seq,slot):
    path=ROOT+'/Montages/'+name
    if lib.does_asset_exist(path): a=load(path)
    else:
        f=unreal.AnimMontageFactory(); f.set_editor_property('source_animation',seq); f.set_editor_property('target_skeleton',seq.get_editor_property('skeleton'))
        a=tools.create_asset(name,ROOT+'/Montages',unreal.AnimMontage,f)
    assert unreal.AscendMeleeEditorLibrary.set_montage_slot(a,slot)
    save(a); return a

legacy=load(ROOT+'/DA_ElementalDragon')
roar=montage('AM_Dragon_Roar',load(SOURCE+'/Animations/Common/El_C_Attack_FireBreath'),'DragonSlot')
assert unreal.AscendDragonEditorLibrary.set_action_timing(roar,.85,unreal.AscendDragonEvent.ROAR)
save(roar)
takeoff=legacy.get_editor_property('take_off_montage')
assert unreal.AscendDragonEditorLibrary.set_action_timing(takeoff,.72,unreal.AscendDragonEvent.TAKE_OFF_SKILL)
save(takeoff)
reaction=montage('AM_Player_DragonRoar',load('/Game/Combat/Melee/Manny/InPlace/Manny_UAL2_StandardHit_Knockback'),'DefaultSlot')

basepath=ROOT+'/Elements/M_DragonSkillPlaceholder'
if lib.does_asset_exist(basepath): base=load(basepath)
else:
    base=tools.create_asset('M_DragonSkillPlaceholder',ROOT+'/Elements',unreal.Material,unreal.MaterialFactoryNew())
    color=unreal.MaterialEditingLibrary.create_material_expression(base,unreal.MaterialExpressionVectorParameter,-250,0)
    color.set_editor_property('parameter_name','Color')
    color.set_editor_property('default_value',unreal.LinearColor(1,.18,.02,1))
    assert unreal.MaterialEditingLibrary.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
    unreal.MaterialEditingLibrary.recompile_material(base); save(base)

# Distinct mechanics; every number below remains editable in its skill DA.
presets=[
    ('Wind','WIND','WIND_FAN','Grass','Green',(.3,.9,.7),dict(waves=3,interval=.7,warning_seconds=.35,speed=850.,radius=28.,impact_radius=65.,damage=14.,fan_count=5,fan_angle=65.,knockback=240.,stagger_seconds=.2)),
    ('Thunder','THUNDER','THUNDER_FIELD','Crystal','Pink',(.65,.2,1.),dict(waves=5,interval=.55,warning_seconds=1.,scatter_min=0.,scatter_max=220.,radius=85.,impact_radius=190.,damage=16.,stagger_seconds=1.2,knockback=0.,knockup=0.)),
    ('Water','WATER','TIDAL_WAVE','Ice','Blue',(.08,.5,1.),dict(waves=2,interval=1.4,warning_seconds=.7,speed=650.,wave_radius=1600.,radius=60.,impact_radius=120.,damage=18.,knockback=600.,knockup=100.,stagger_seconds=.45)),
    ('Fire','FIRE','METEOR_RAIN','Lava','Red',(1.,.12,.025),dict(waves=16,interval=.35,warning_seconds=.8,spawn_height=1000.,speed=1300.,radius=75.,impact_radius=210.,scatter_min=60.,scatter_max=550.,damage=28.,max_active_meteors=8)),
    ('Earth','EARTH','EARTH_LINE','Rock','Yellow',(.48,.26,.08),dict(waves=6,interval=.25,warning_seconds=.75,line_spacing=230.,radius=110.,impact_radius=200.,damage=24.,stagger_seconds=.55,knockback=420.,knockup=220.)),
]
original=load('/Game/Blueprints/AI/BP_ElementalDragon')
profiles={}
bodies={}
for name,element,pattern,theme,eye,color,tuning in presets:
    materialpath=ROOT+'/Elements/MI_Skill_'+name
    if lib.does_asset_exist(materialpath): mat=load(materialpath)
    else: mat=tools.create_asset('MI_Skill_'+name,ROOT+'/Elements',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(mat,base)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mat,'Color',unreal.LinearColor(*color,1))
    save(mat)
    skill=data('DA_DragonSkill_'+name,unreal.AscendDragonSkillProfile)
    set_all(skill,dict(pattern=getattr(unreal.AscendDragonSkillPattern,pattern),material=mat,**tuning))
    save(skill)
    profile=duplicate(legacy,ROOT+'/Elements/DA_Dragon_'+name)
    config=profile.get_editor_property('roar')
    set_all(config,dict(enabled=True,knockback_radius=700.,knockback=900.,knockup=200.,stagger_seconds=.85,cooldown=18.,player_reaction=reaction))
    impulse=config.get_editor_property('feedback')
    set_all(impulse,dict(shake_duration=.75,shake_location_amplitude=12.,shake_rotation_amplitude=2.5,shake_frequency=19.,shake_falloff=1.8,kick_amplitude=7.,kick_rotation=1.2,rumble_intensity=.85,rumble_duration=.55,rumble_left_large=True,rumble_right_large=True))
    config.set_editor_property('feedback',impulse)
    set_all(profile,dict(element=getattr(unreal.AscendElement,element),take_off_skill=skill,roar=config,alert_montage=roar))
    save(profile); profiles[name]=profile
    body=load(SOURCE+'/Materials/Toon/MI_El_Toon_'+theme)
    bodies[name]=(body,load(SOURCE+'/Materials/Eyes/MI_Glow_'+eye))
    # Normal attack spheres also follow the element's color; the existing GAS shot is retained.
    shot=profile.get_editor_property('enemy_ranged_attack')
    projectile=duplicate(shot.get_editor_property('projectile_profile'),ROOT+'/Elements/DA_DragonProjectile_'+name)
    projectile.set_editor_property('material_override',mat); save(projectile)
    shot.set_editor_property('projectile_profile',projectile); profile.set_editor_property('enemy_ranged_attack',shot); save(profile)
    bp=duplicate(original,'/Game/Blueprints/AI/Dragons/BP_Dragon_'+name)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo=unreal.get_default_object(bp.generated_class()); cdo.set_editor_property('dragon_profile',profile)
    bind_element(cdo,profile)
    cdo.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile',profile)
    mesh=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
    mesh.set_material(0,bodies[name][0]); mesh.set_material(1,bodies[name][1])
    unreal.BlueprintEditorLibrary.compile_blueprint(bp); save(bp)

# Existing placed dragon and legacy class become Fire. Other new variants remain placeable assets.
fire=profiles['Fire']
cdo=unreal.get_default_object(original.generated_class())
cdo.set_editor_property('dragon_profile',fire)
bind_element(cdo,fire)
cdo.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile',fire)
mesh=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
mesh.set_material(0,bodies['Fire'][0]); mesh.set_material(1,bodies['Fire'][1])
unreal.BlueprintEditorLibrary.compile_blueprint(original); save(original)
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if isinstance(actor,unreal.AscendElementalDragon) and actor.get_class()==original.generated_class():
        actor.modify(); actor.set_editor_property('dragon_profile',fire)
        bind_element(actor,fire)
        actor.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile',fire)
        mesh=actor.get_component_by_class(unreal.SkeletalMeshComponent)
        mesh.set_material(0,bodies['Fire'][0]); mesh.set_material(1,bodies['Fire'][1])
        actor.set_actor_label('Fire Dragon')
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
print('DRAGON_ELEMENTS_SETUP_COMPLETE',list(profiles))
