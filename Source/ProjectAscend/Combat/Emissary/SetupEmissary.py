"""Unreal Python: create five editable enemies; preserve imported source assets."""
import unreal
ROOT='/Game/Combat/ElementalEmissary'
SOURCE='/Game/ArtAsset/Character/Monster/T2/EarthElemental'
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
def load(p):
    a=unreal.load_asset(p); assert a,p; return a
def save(a): assert lib.save_loaded_asset(a,only_if_is_dirty=False)
def create(name,folder,cls,factory):
    p=folder+'/'+name
    return load(p) if lib.does_asset_exist(p) else tools.create_asset(name,folder,cls,factory)
def dup(a,path): return load(path) if lib.does_asset_exist(path) else lib.duplicate_asset(a.get_path_name(),path)
def props(a,**values):
    for k,v in values.items():a.set_editor_property(k,v)
def data(name,cls,folder=ROOT+'/Profiles'):
    f=unreal.DataAssetFactory();props(f,data_asset_class=cls);return create(name,folder,cls,f)
def seq(name):return load(SOURCE+'/Animations/EarthElemental_Anim_'+name)
def montage(name,source):
    f=unreal.AnimMontageFactory();props(f,source_animation=source,target_skeleton=source.get_editor_property('skeleton'))
    a=create('AM_Emissary_'+name,ROOT+'/Montages',unreal.AnimMontage,f)
    assert unreal.AscendMeleeEditorLibrary.set_montage_slot(a,'EmissarySlot')
    for p,t in [('blend_in',.18),('blend_out',.22)]:
        b=a.get_editor_property(p);props(b,blend_time=t);props(a,**{p:b})
    save(a);return a

mesh=load(SOURCE+'/Meshes/SK_EarthElemental'); skeleton=mesh.get_editor_property('skeleton')
f=unreal.BlendSpaceFactory1D();props(f,target_skeleton=skeleton)
blend=create('BS_Emissary_Move',ROOT,unreal.BlendSpace1D,f)
f=unreal.AnimBlueprintFactory();props(f,target_skeleton=skeleton,parent_class=unreal.AscendEmissaryAnimInstance)
abp=create('ABP_ElementalEmissary',ROOT,unreal.AnimBlueprint,f)
assert unreal.AscendEmissaryEditorLibrary.build_animation(abp,blend,[seq('idle'),seq('walk'),seq('run')],[0.,160.,320.])
for a in [blend,abp,skeleton]:save(a)
left=montage('MeleeLeft',seq('attack'));right=montage('MeleeRight',seq('Attack01'))
assert unreal.AscendEmissaryEditorLibrary.set_timing(left,False,.91,1.18,[])
assert unreal.AscendEmissaryEditorLibrary.set_timing(right,False,1.03,1.57,[])
save(left);save(right)
hit=montage('Hit',seq('hit'));ready=montage('Alert',seq('Ready'));idle=montage('IdleLook',seq('Idle01'));death=montage('Death',seq('Death'))
props(death,enable_auto_blend_out=False);save(death)

# Add the project's hit-rim interface to a copy, retaining textures and authored stone shading.
material_path=ROOT+'/Materials/M_Emissary_Combat'
fresh=not lib.does_asset_exist(material_path)
master=dup(load(SOURCE+'/Materials/M_EarthElemental_MasterMaterial'),material_path)
mel=unreal.MaterialEditingLibrary
if fresh:
    original=mel.get_material_property_input_node(master,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    original_output=mel.get_material_property_input_node_output_name(master,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert original,'Original emissive input missing'
    intensity=mel.create_material_expression(master,unreal.MaterialExpressionScalarParameter,0,600)
    props(intensity,parameter_name='RimIntensity',default_value=0.)
    exponent=mel.create_material_expression(master,unreal.MaterialExpressionScalarParameter,0,700)
    props(exponent,parameter_name='RimExponentIn',default_value=2.)
    color=mel.create_material_expression(master,unreal.MaterialExpressionVectorParameter,0,800)
    props(color,parameter_name='RimColor',default_value=unreal.LinearColor(1,1,1,1))
    fresnel=mel.create_material_expression(master,unreal.MaterialExpressionFresnel,200,700)
    a=mel.create_material_expression(master,unreal.MaterialExpressionMultiply,400,600)
    b=mel.create_material_expression(master,unreal.MaterialExpressionMultiply,600,600)
    add=mel.create_material_expression(master,unreal.MaterialExpressionAdd,800,600)
    for source,out,dest,pin in [(exponent,'',fresnel,'ExponentIn'),(fresnel,'',a,'A'),(intensity,'',a,'B'),(a,'',b,'A'),(color,'',b,'B'),(original,original_output,add,'A'),(b,'',add,'B')]:
        assert mel.connect_material_expressions(source,out,dest,pin),(source,dest,pin)
    assert mel.connect_material_property(add,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(master);save(master)

# Separate placeholder material assets; replacing ProjectileProfile later adds VFX without AI changes.
path=ROOT+'/Materials/M_Emissary_Projectile'
if lib.does_asset_exist(path):ball_master=load(path)
else:
    ball_master=create('M_Emissary_Projectile',ROOT+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    color=mel.create_material_expression(ball_master,unreal.MaterialExpressionVectorParameter,-200,0)
    props(color,parameter_name='Color',default_value=unreal.LinearColor(1,1,1,1))
    assert mel.connect_material_property(color,'',unreal.MaterialProperty.MP_BASE_COLOR)
    mel.recompile_material(ball_master);save(ball_master)

reference=unreal.get_default_object(lib.load_blueprint_class('/Game/Blueprints/AI/BP_Saber'))
ability_reference=load('/Game/Combat/ElementalDragon/DA_ElementalDragon_Abilities')
presets=[
    ('Wind','Green',unreal.AscendElement.WIND,(.15,.9,.5),320.,10.,1250.,16.,3,26.,[1.25]),
    ('Thunder','Violet',unreal.AscendElement.THUNDER,(.6,.16,1.),320.,9.,1700.,12.,1,0.,[1.25,2.02,2.42]),
    ('Water','Blue',unreal.AscendElement.WATER,(.05,.4,1.),350.,20.,650.,38.,1,0.,[1.25]),
    ('Fire','Red',unreal.AscendElement.FIRE,(1.,.1,.025),320.,15.,950.,24.,1,0.,[1.25,2.02]),
    ('Earth','Orange',unreal.AscendElement.EARTH,(.6,.3,.045),420.,32.,550.,48.,1,0.,[1.25]),
]
projectile_fx = {'Wind': '15', 'Thunder': '02', 'Water': '08', 'Fire': '06', 'Earth': '11'}
for name,theme,element,color,health,damage,speed,radius,fan,angle,times in presets:
    body=dup(load(SOURCE+'/Materials/Instances/MI_EarthElemental_'+theme),ROOT+'/Materials/MI_Emissary_'+name)
    mel.set_material_instance_parent(body,master);save(body)
    mat=create('MI_EmissaryShot_'+name,ROOT+'/Materials',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mat,ball_master);mel.set_material_instance_vector_parameter_value(mat,'Color',unreal.LinearColor(*color,1));save(mat)
    ball=data('DA_EmissaryProjectile_'+name,unreal.AscendProjectileProfile)
    number = projectile_fx[name]
    flight = load(f'/Game/Projectiles_Spells_VFX_Vol_2/Effects/Projectile_{number}/Lvl_1/NS_Projectile_{number}_Lvl_1')
    props(ball,mesh=None,material_override=None,life_span=4.5,gravity_scale=0.,
          flight_niagara=flight,flight_fx_transform=unreal.Transform(scale=[radius/60]*3));save(ball)
    spell=montage('Spell_'+name,seq('Spell'))
    assert unreal.AscendEmissaryEditorLibrary.build_spell(spell,seq('SpellReady'),seq('Spell'),seq('SpellChannel'),.4,1.4,1.2)
    assert unreal.AscendEmissaryEditorLibrary.set_timing(spell,True,.4,0.,times);save(spell)
    shot=unreal.AscendRangedAttack();props(shot,projectile_profile=ball,damage=damage,projectile_speed=speed,projectile_radius=radius)
    attacks=[]
    for label,m,bone,maxrange,dmg in [('LeftSlam',left,'Hand_L',245.,18.),('RightSlam',right,'Hand_R',220.,22.)]:
        a=unreal.AscendEmissaryAttack();props(a,name=label,montage=m,hit_bone=bone,max_range=maxrange,melee_damage=dmg,hit_radius=60.,aim_lock_time=.5,cooldown=3.2,recovery=.55);attacks.append(a)
    a=unreal.AscendEmissaryAttack();props(a,name=name+'Spell',montage=spell,spell=True,min_range=210.,max_range=1600.,shot=shot,fan_count=fan,fan_angle=angle,aim_lock_time=.85,cooldown=4.3,recovery=.7,cast_bone='Hand_R');attacks.append(a)
    profile=data('DA_Emissary_'+name,unreal.AscendEmissaryProfile)
    props(profile,element=element,attacks=attacks,alert_montage=ready,idle_montage=idle,death_montage=death,
          locomotion_anim_class=abp.generated_class(),combat_style=unreal.AscendCombatProfileStyle.FIGHTER,
          hit_front_montage=hit,hit_back_montage=hit,hit_left_montage=hit,hit_right_montage=hit,
          hit_reaction_min_interval=1.6,hit_reaction_play_rate=1.35,hit_reaction_material=load('/Game/Materials/DA_HitReact_Enemy'),enemy_ranged_attack=shot)
    save(profile)
    abilities=dup(ability_reference,ROOT+'/Profiles/DA_EmissaryAbilities_'+name)
    entries=[]
    for src in abilities.get_editor_property('granted_attribute_initializers'):
        entry=unreal.AscendAbilitySet_AttributeInitializer()
        for p in ['attribute_tag','base_value','override_current_value','current_value']:props(entry,**{p:src.get_editor_property(p)})
        if str(entry.get_editor_property('attribute_tag').get_editor_property('tag_name')) in ['Attribute.Health','Attribute.MaxHealth']:props(entry,base_value=health,override_current_value=False)
        entries.append(entry)
    props(abilities,granted_attribute_initializers=entries);save(abilities)
    f=unreal.BlueprintFactory();props(f,parent_class=unreal.AscendElementalEmissary)
    bp=create('BP_Emissary_'+name,'/Game/Blueprints/AI/Emissaries',unreal.Blueprint,f)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo=unreal.get_default_object(bp.generated_class())
    props(cdo,emissary_profile=profile,ability_set=abilities,auto_possess_ai=unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
    cdo.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile',profile)
    sk=cdo.get_component_by_class(unreal.SkeletalMeshComponent);sk.set_skeletal_mesh_asset(mesh);sk.set_anim_instance_class(abp.generated_class());sk.set_material(0,body)
    props(sk,relative_location=unreal.Vector(0,0,-95),relative_rotation=unreal.Rotator(pitch=0,yaw=-90,roll=0),relative_scale3d=unreal.Vector(1,1,1))
    props(cdo.get_component_by_class(unreal.AscendElementComponent),initial_element=element,profile=load('/Game/Combat/Elements/DA_Elements'))
    props(cdo.get_component_by_class(unreal.WidgetComponent),widget_class=unreal.load_class(None,'/Game/UI/WBP_WorldHealthBar.WBP_WorldHealthBar_C'))
    energy=cdo.get_component_by_class(unreal.AscendEnergyComponent)
    props(energy,energy_profile=reference.get_component_by_class(unreal.AscendEnergyComponent).get_editor_property('energy_profile'),drops_energy_on_death=True,can_absorb_energy=False)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp);save(bp)
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
print('EMISSARY_SETUP_COMPLETE: Wind Thunder Water Fire Earth')
