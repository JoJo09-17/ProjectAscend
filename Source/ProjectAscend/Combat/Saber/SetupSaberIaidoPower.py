"""Author Saber's LB Iaido and RB Power; run after rebuilding the skill profile module.

The two skills own separate Manny sequences, montages and DAs. Original Katana
assets and ordinary light/heavy attacks remain the source of their existing data.
"""
import json
import runpy
from pathlib import Path
import unreal

EA = unreal.EditorAssetLibrary
LIB = unreal.AscendMeleeEditorLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
SOURCE_ROOT = '/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/01_Version_01/'
SPECS = [
    dict(name='Iaido', property='saber_skill2', tag='InputTag.Ability.Slot2',
         source='02_Combo_Attack_02/AS_Combo_Attack_02_04_Seq', damage=60., cost=20., cooldown=5.,
         hit_start=.12, hit_duration=.11, blink=.10, airborne=False,
         extent=(170, 120, 110), offset=(100, 0, 0)),
    dict(name='Power', property='saber_ultimate', tag='InputTag.Ability.Slot1',
         source='17_Power_Attack/AS_Power_Attack_Seq', damage=150., cost=100., cooldown=10.,
         hit_start=1.12, hit_duration=.88, blink=None, airborne=True,
         extent=(240, 220, 180), offset=(120, 0, 0)),
]


def load(path):
    result = unreal.load_asset(path)
    assert result, path
    return result


def props(obj, **values):
    for field, value in values.items():
        obj.set_editor_property(field, value)


def ordinary_signature(profile):
    return {
        'light': [s.export_text() for s in profile.light_attacks],
        'heavy': [s.export_text() for s in profile.heavy_attacks],
        'attachments': [a.export_text() for a in profile.weapon_attachments],
        'blade_base_offset': profile.blade_base_offset.export_text(),
        'blade_rotation': profile.blade_rotation.export_text(),
        'blade_length': profile.blade_length,
    }


def key_name(mapping):
    return str(mapping.get_editor_property('key').get_editor_property('key_name'))


profile = load('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
spin = profile.get_editor_property('saber_skill1')
assert isinstance(spin, unreal.AscendFighterSkillProfile)
before = ordinary_signature(profile)
spin_stages_before = [s.export_text() for s in spin.stages]
source_mesh = load('/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequins/Meshes/SKM_Manny_Simple')
target_mesh = load('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
target_skeleton = target_mesh.get_editor_property('skeleton')
retargeter = load('/Game/Combat/Melee/Rigs/RTG_Katana_Manny')
report = {'ordinary_before': before, 'skills': []}

for spec in SPECS:
    folder = '/Game/Combat/Saber/Skills/' + spec['name']
    original = load(SOURCE_ROOT + spec['source'])
    destination = folder + '/Manny/Saber' + spec['name'] + '_' + original.get_name()
    sequence = unreal.load_asset(destination)
    if not sequence:
        results = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [EA.find_asset_data(original.get_path_name())], source_mesh, target_mesh, retargeter,
            prefix='Saber' + spec['name'] + '_', include_referenced_assets=False, overwrite_existing_files=False)
        assert len(results) == 1, destination
        sequence = results[0].get_asset()
        assert EA.rename_asset(sequence.get_path_name(), destination)
    assert sequence.get_editor_property('skeleton') == target_skeleton
    assert abs(sequence.get_play_length() - original.get_play_length()) < .001
    if spec['blink'] is not None:
        # Removing root travel alone leaves the retargeted translation in pelvis.
        # This cancels complete component-space planar travel before the teleport.
        assert LIB.make_locomotion_in_place(sequence)
    else:
        # Katana retargeting moves authored root motion into pelvis. Restore the
        # original root and compensate its children to preserve component poses.
        assert LIB.restore_authored_root_motion(sequence, original)
    props(sequence, enable_root_motion=True, force_root_lock=True,
          root_motion_root_lock=unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    if spec['name'] == 'Power':
        frame_rate = sequence.get_editor_property('data_model_interface').get_frame_rate()
        if frame_rate.numerator / frame_rate.denominator < 720:
            assert LIB.refine_fighter_skill_foot_ik(sequence, 240)
        # The authored flips still leave 4.79 cm subframe IK error at 240 Hz.
        # Only Power needs the denser bake; retain its original auxiliary root.
        ik_tools = runpy.run_path(str(Path(__file__).with_name('RefineSaberPowerFootIK.py')))
        ik_tools['refine_power_foot_ik'](sequence)
    else:
        assert LIB.refine_fighter_skill_foot_ik(sequence, 240)
    assert EA.save_loaded_asset(sequence, only_if_is_dirty=False)

    montage_name = 'AM_Manny_Saber_' + spec['name']
    montage = unreal.load_asset(folder + '/Montages/' + montage_name)
    if not montage:
        factory = unreal.AnimMontageFactory()
        props(factory, source_animation=sequence, target_skeleton=target_skeleton)
        montage = TOOLS.create_asset(montage_name, folder + '/Montages', unreal.AnimMontage, factory)
    assert montage and abs(montage.get_play_length() - sequence.get_play_length()) < .001
    assert LIB.set_montage_slot(montage, 'MeleeSlot')
    assert LIB.set_fighter_skill_windows(montage, [unreal.Vector2D(spec['hit_start'], spec['hit_duration'])])
    if spec['blink'] is not None:
        assert spec['blink'] < spec['hit_start']
        assert LIB.set_melee_blink_time(montage, spec['blink'], True)
    assert LIB.get_melee_blink_notify_count(montage) == int(spec['blink'] is not None)
    for field, blend_time in (('blend_in', .06), ('blend_out', .12)):
        blend = montage.get_editor_property(field)
        blend.set_editor_property('blend_time', blend_time)
        montage.set_editor_property(field, blend)
    assert EA.save_loaded_asset(montage, only_if_is_dirty=False)

    skill_name = 'DA_Saber_' + spec['name']
    skill = unreal.load_asset(folder + '/' + skill_name)
    if not skill:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.AscendFighterSkillProfile)
        skill = TOOLS.create_asset(skill_name, folder, unreal.AscendFighterSkillProfile, factory)
    attack = unreal.AscendMeleeAttack()
    props(attack, montage=montage, damage=spec['damage'], damage_multiplier=1., play_rate=1.,
          combo_transition_time=-1., hit_feedback_scale=1.2 if spec['blink'] else 1.6,
          blink_behind_locked_target=spec['blink'] is not None,
          blink_behind_distance=130., blink_max_target_range=1200.)
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="' + spec['tag'] + '")')
    props(skill, execution=unreal.AscendMeleeSkillExecution.SINGLE_ATTACK, stages=[attack], input_tag=tag,
          activation_energy_cost=spec['cost'], cooldown_seconds=spec['cooldown'],
          require_target=spec['blink'] is not None, target_half_angle=80., target_max_height_difference=160.,
          enable_area_hitboxes=True, single_hitbox_half_extent=unreal.Vector(*spec['extent']),
          single_hitbox_offset=unreal.Vector(*spec['offset']), use_airborne_root_motion=spec['airborne'],
          enable_rush_tracking=False, rush_energy_cost_per_punch=0.,
          allow_dodge_cancel=True, can_interrupt_light_attack=True)
    assert EA.save_loaded_asset(skill, only_if_is_dirty=False)
    profile.set_editor_property(spec['property'], skill)
    report['skills'].append(dict(spec, source=original.get_path_name(), sequence=sequence.get_path_name(),
                                 montage=montage.get_path_name(), skill=skill.get_path_name(),
                                 length=sequence.get_play_length()))

# The existing RT skill keeps all stage tuning and its per-hit elemental cost.
spin.set_editor_property('cooldown_seconds', 5.)
assert spin_stages_before == [s.export_text() for s in spin.stages]
assert EA.save_loaded_asset(spin, only_if_is_dirty=False)
assert before == ordinary_signature(profile)
assert EA.save_loaded_asset(profile, only_if_is_dirty=False)

# Only LB changes owner; preserve X and every other mapping, modifier and trigger.
context = load('/Game/Input/IMC_Default')
data = context.get_editor_property('default_key_mappings')
mappings = list(data.get_editor_property('mappings'))
non_lb_before = [m.export_text() for m in mappings if key_name(m) != 'Gamepad_LeftShoulder']
skill_action = load('/Game/Input/Actions/IA_GamepadSkill2')
props(skill_action, value_type=unreal.InputActionValueType.BOOLEAN, triggers=[])
assert EA.save_loaded_asset(skill_action, only_if_is_dirty=False)
mappings = [m for m in mappings if key_name(m) != 'Gamepad_LeftShoulder']
entry = unreal.EnhancedActionKeyMapping()
input_key = unreal.Key()
input_key.set_editor_property('key_name', 'Gamepad_LeftShoulder')
props(entry, action=skill_action, key=input_key)
mappings.append(entry)
assert non_lb_before == [m.export_text() for m in mappings if key_name(m) != 'Gamepad_LeftShoulder']
data.set_editor_property('mappings', mappings)
context.set_editor_property('default_key_mappings', data)
assert EA.save_loaded_asset(context, only_if_is_dirty=False)
assert before == ordinary_signature(profile)
report.update(status='complete', ordinary_preserved=True, spin=spin.get_path_name(), spin_cooldown=5.,
              input={'LB': 'IA_GamepadSkill2', 'RB': 'IA_GamepadSkill1', 'RT': 'IA_GamepadSkill3'})
Path(unreal.Paths.project_saved_dir(), 'SaberIaidoPowerSetup.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('SABER_IAIDO_POWER_CONFIGURED', [(row['name'], row['skill']) for row in report['skills']])
