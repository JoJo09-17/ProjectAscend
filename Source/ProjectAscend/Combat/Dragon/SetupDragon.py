"""Idempotent asset setup. Run via Unreal Python after compiling the module."""
import unreal

SOURCE = '/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon'
ROOT = '/Game/Combat/ElementalDragon'
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary

def load(path):
    obj = unreal.load_asset(path)
    assert obj, path
    return obj

def save(obj):
    assert lib.save_loaded_asset(obj, only_if_is_dirty=False), obj.get_path_name()

def create(name, folder, cls, factory):
    path = folder + '/' + name
    return load(path) if lib.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)

def montage(label, source, rate=1.0):
    seq = load(SOURCE + '/Animations/' + source)
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', seq)
    factory.set_editor_property('target_skeleton', seq.get_editor_property('skeleton'))
    asset = create('AM_Dragon_' + label, ROOT + '/Montages', unreal.AnimMontage, factory)
    assert unreal.AscendMeleeEditorLibrary.set_montage_slot(asset, 'DragonSlot')
    for prop, time in [('blend_in', .18), ('blend_out', .22)]:
        value = asset.get_editor_property(prop)
        value.set_editor_property('blend_time', time)
        asset.set_editor_property(prop, value)
    save(asset)
    return asset

factory = unreal.DataAssetFactory()
factory.set_editor_property('data_asset_class', unreal.AscendDragonProfile)
profile = create('DA_ElementalDragon', ROOT, unreal.AscendDragonProfile, factory)

# Animation seconds, not wall timers: these notifies follow montage rate changes.
definitions = [
    ('Bite', 'Common/El_C_Attack_Bite_Front', 'head', 24., 0., 310., -48., 48., .84, 1.26, 2.8, .45, False),
    ('ClawLeft', 'Common/El_C_Attack_Paw_Left', 'l-hand', 18., 0., 290., -85., 30., .84, 1.16, 3.5, .40, False),
    ('ClawRight', 'Common/El_C_Attack_Paw_Right', 'r-hand', 18., 0., 290., -30., 85., .84, 1.16, 3.5, .40, False),
    ('TailLeft', 'In_Place/El_IP_Attack_Tail_Left', 'tail07', 28., 0., 350., -180., -65., .78, 1.80, 5.0, .75, False),
    ('TailRight', 'In_Place/El_IP_Attack_Tail_Right', 'tail07', 28., 0., 350., 65., 180., .78, 1.80, 5.0, .75, False),
    ('FireBall', 'Common/El_C_Attack_FireBall', 'jaw', 16., 450., 1800., -22., 22., 1.06, 1.2, 4.5, .65, True),
]
attacks = []
for label, source, bone, damage, minimum, maximum, amin, amax, start, end, cooldown, recovery, projectile in definitions:
    asset = montage(label, source)
    assert unreal.AscendDragonEditorLibrary.set_attack_timing(asset, start, end, projectile)
    save(asset)
    attack = unreal.AscendDragonAttack()
    for prop, value in dict(name=label, montage=asset, hit_bone=bone, damage=damage, min_range=minimum,
                            max_range=maximum, min_angle=amin, max_angle=amax, cooldown=cooldown,
                            recovery=recovery, projectile=projectile, hit_radius=65. if 'Tail' in label else 55.).items():
        attack.set_editor_property(prop, value)
    attacks.append(attack)
profile.set_editor_property('attacks', attacks)
profile.set_editor_property('idle_montages', [montage('LookLeft','Common/El_C_Idle_Look_Left'), montage('LookRight','Common/El_C_Idle_Look_Right'), montage('Smell','Common/El_C_Idle_Smell'), montage('Scratch','Common/El_C_Idle_Scratch')])
profile.set_editor_property('alert_montage', montage('Alert','Common/El_C_Idle_Sneak_Shoulder_Shake'))
profile.set_editor_property('hit_left_montage', montage('HitLeft','Common/El_C_Damage_Front_Left'))
profile.set_editor_property('hit_right_montage', montage('HitRight','Common/El_C_Damage_Front_Right'))
profile.set_editor_property('hit_front_montage', profile.get_editor_property('hit_right_montage'))
profile.set_editor_property('hit_back_montage', profile.get_editor_property('hit_left_montage'))
profile.set_editor_property('hit_reaction_min_interval', 2.5)
profile.set_editor_property('hit_reaction_play_rate', 1.65)
profile.set_editor_property('combat_style', unreal.AscendCombatProfileStyle.FIGHTER)
profile.set_editor_property('hit_reaction_material', load('/Game/Materials/DA_HitReact_Enemy'))
factory = unreal.DataAssetFactory()
factory.set_editor_property('data_asset_class', unreal.AscendProjectileProfile)
ball = create('DA_ElementalDragon_Projectile', ROOT, unreal.AscendProjectileProfile, factory)
ball.set_editor_property('mesh', load('/Engine/BasicShapes/Sphere'))
ball.set_editor_property('mesh_transform', unreal.Transform(scale=[.36,.36,.36]))
ball.set_editor_property('life_span', 4.)
ball.set_editor_property('gravity_scale', 0.)
save(ball)
shot = unreal.AscendRangedAttack()
for key, value in dict(projectile_profile=ball, damage=16., projectile_speed=950., projectile_radius=18.).items():
    shot.set_editor_property(key, value)
profile.set_editor_property('enemy_ranged_attack', shot)
death = montage('Death','Common/El_C_Death_02')
death.set_editor_property('enable_auto_blend_out', False)
save(death)
profile.set_editor_property('death_montage', death)
save(profile)

mesh = load(SOURCE + '/Meshes/SK_Elemental_Dragon_Toon')
factory = unreal.BlendSpaceFactory1D()
factory.set_editor_property('target_skeleton', mesh.skeleton)
blend = create('BS_Dragon_Ground', ROOT, unreal.BlendSpace1D, factory)
factory = unreal.AnimBlueprintFactory()
factory.set_editor_property('target_skeleton', mesh.skeleton)
factory.set_editor_property('parent_class', unreal.AscendDragonAnimInstance)
abp = create('ABP_ElementalDragon', ROOT, unreal.AnimBlueprint, factory)
sequences = [load(SOURCE+'/Animations/'+s) for s in ['In_Place/El_IP_WalkBack','Common/El_C_Idle_Combat','In_Place/El_IP_Walk_Forward','In_Place/El_IP_Trot_Forward','In_Place/El_IP_Run_Forward']]
assert unreal.AscendDragonEditorLibrary.build_animation(abp, blend, sequences, [-120.,0.,150.,300.,520.])
save(blend)
save(abp)
save(mesh.skeleton)
profile.set_editor_property('locomotion_anim_class', abp.generated_class())
save(profile)

# Use the project's normal startup AbilitySet and death ability, with per-enemy HP.
reference = unreal.get_default_object(lib.load_blueprint_class('/Game/Blueprints/AI/BP_Saber'))
ability_path = ROOT + '/DA_ElementalDragon_Abilities'
abilities = load(ability_path) if lib.does_asset_exist(ability_path) else lib.duplicate_asset(reference.get_editor_property('ability_set').get_path_name(), ability_path)
initializers = []
for source_entry in abilities.get_editor_property('granted_attribute_initializers'):
    entry = unreal.AscendAbilitySet_AttributeInitializer()
    for field in ['attribute_tag', 'base_value', 'override_current_value', 'current_value']:
        entry.set_editor_property(field, source_entry.get_editor_property(field))
    tag = str(entry.get_editor_property('attribute_tag').get_editor_property('tag_name'))
    if tag in ['Attribute.Health', 'Attribute.MaxHealth']:
        entry.set_editor_property('base_value', 900.)
        entry.set_editor_property('override_current_value', False)
    initializers.append(entry)
abilities.set_editor_property('granted_attribute_initializers', initializers)
save(abilities)

factory = unreal.BlueprintFactory()
factory.set_editor_property('parent_class', unreal.AscendElementalDragon)
bp = create('BP_ElementalDragon', '/Game/Blueprints/AI', unreal.Blueprint, factory)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
dragon = unreal.get_default_object(bp.generated_class())
dragon.set_editor_property('dragon_profile', profile)
dragon.set_editor_property('ability_set', abilities)
dragon.set_editor_property('auto_possess_ai', unreal.AutoPossessAI.PLACED_IN_WORLD_OR_SPAWNED)
component = dragon.get_component_by_class(unreal.SkeletalMeshComponent)
component.set_skeletal_mesh_asset(mesh)
component.set_anim_instance_class(abp.generated_class())
component.set_editor_property('relative_location', unreal.Vector(0,0,-110))
component.set_editor_property('relative_rotation', unreal.Rotator(pitch=0, yaw=-90, roll=0))
component.set_editor_property('relative_scale3d', unreal.Vector(.8,.8,.8))
dragon.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile', profile)
bar = dragon.get_component_by_class(unreal.WidgetComponent)
bar.set_editor_property('widget_class', unreal.load_class(None,'/Game/UI/WBP_WorldHealthBar.WBP_WorldHealthBar_C'))
energy = dragon.get_component_by_class(unreal.AscendEnergyComponent)
energy.set_editor_property('energy_profile', reference.get_component_by_class(unreal.AscendEnergyComponent).get_editor_property('energy_profile'))
energy.set_editor_property('drops_energy_on_death', True)
energy.set_editor_property('can_absorb_energy', False)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
save(bp)
# Repair existing placed instances, including the +90 pitch workaround for the old bad mesh rotation.
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if isinstance(actor, unreal.AscendElementalDragon):
        actor.modify()
        placed_mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
        placed_mesh.set_editor_property('relative_rotation', unreal.Rotator(pitch=0,yaw=-90,roll=0))
        rotation = actor.get_actor_rotation()
        if abs(rotation.pitch-90) < .1 and abs(rotation.roll) < .1:
            actor.set_actor_rotation(unreal.Rotator(pitch=0,yaw=rotation.yaw,roll=0),False)
        actor.set_editor_property('ability_set', abilities)
        actor.set_editor_property('dragon_profile', profile)
        actor.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile', profile)
        actor.get_component_by_class(unreal.WidgetComponent).set_editor_property('widget_class', bar.get_editor_property('widget_class'))
        actor.get_component_by_class(unreal.AscendEnergyComponent).set_editor_property('energy_profile', energy.get_editor_property('energy_profile'))
        actor.get_component_by_class(unreal.AscendEnergyComponent).set_editor_property('drops_energy_on_death', True)
        # Legacy horizontal capsules were placed with their center at floor height.
        p = actor.get_actor_location()
        pawns = [a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a, unreal.Pawn)]
        hit = unreal.SystemLibrary.line_trace_single(actor,p+unreal.Vector(0,0,300),p-unreal.Vector(0,0,500),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,pawns,unreal.DrawDebugTrace.NONE,True).to_tuple()
        half = actor.get_component_by_class(unreal.CapsuleComponent).get_scaled_capsule_half_height()
        if hit[0] and hit[7].z > .7 and p.z-half < hit[5].z:
            actor.set_actor_location(unreal.Vector(p.x,p.y,hit[5].z+half+2),False,True)
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.log('ELEMENTAL_DRAGON_SETUP_COMPLETE ' + bp.get_path_name())
# Full rebuild includes the aerial graph and preserves a single shared combat DA.
from pathlib import Path
exec(compile(Path(__file__).with_name('SetupDragonFlight.py').read_text(encoding='utf-8'),str(Path(__file__).with_name('SetupDragonFlight.py')),'exec'))
