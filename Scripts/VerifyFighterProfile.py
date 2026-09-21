"""Verify the Fighter profile, its chains, dodge set and player blueprint wiring."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Fighter'
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
assert profile
library = unreal.AscendMeleeEditorLibrary
report = {'profile': profile.get_path_name()}

assert profile.get_editor_property('combat_style') == unreal.AscendCombatProfileStyle.FIGHTER, 'style'
assert unreal.AscendMeleeProfile.is_melee_style(unreal.AscendCombatProfileStyle.FIGHTER), 'melee style helper'
anim_class = profile.get_editor_property('locomotion_anim_class')
assert anim_class and anim_class.get_name().startswith('ABP_Fighter_Manny'), 'anim class'
report['anim_class'] = anim_class.get_name()

lights = profile.get_editor_property('light_attacks')
heavies = profile.get_editor_property('heavy_attacks')
assert len(lights) == 4 and len(heavies) == 4, (len(lights), len(heavies))
for label, attacks in (('light', lights), ('heavy', heavies)):
    for index, attack in enumerate(attacks):
        montage = attack.get_editor_property('montage')
        assert montage, (label, index)
        assert library.get_montage_slot(montage) == 'MeleeSlot', (label, index, str(library.get_montage_slot(montage)))
        assert library.get_melee_window_count(montage) == 1, (label, index)
        assert attack.get_editor_property('damage') > 0, (label, index)
        assert montage.get_play_length() > .3, (label, index)
report['light'] = [a.get_editor_property('montage').get_name() for a in lights]
report['heavy'] = [a.get_editor_property('montage').get_name() for a in heavies]

dodge = profile.get_editor_property('dodge')
directional = dodge.get_editor_property('directional')
assert len(directional) == 9, len(directional)
expected_order = ['Dodge_Back', 'Dodge_Back_L_45', 'Dodge_L', 'Dodge_Front_L_45', 'Dodge_Front',
                  'Dodge_Front_R_45', 'Dodge_R', 'Dodge_Back_R_45', 'Dodge_Back']
for index, (montage, expected) in enumerate(zip(directional, expected_order)):
    assert montage, index
    assert montage.get_name() == f'AM_Manny_Fighter_{expected}', (index, montage.get_name())
    assert library.get_montage_slot(montage) == 'MeleeSlot', index
assert dodge.get_editor_property('to_run'), 'dodge to run'
report['dodge'] = [m.get_name() for m in directional]
report['dodge_to_run'] = dodge.get_editor_property('to_run').get_name()

# Dodge clips must be in place. The pack animates travel on the root bone without flagging root
# motion, so a clip that is merely "root locked" still drags the mesh away from the capsule.
MANNY = ROOT + '/Manny'
DODGE_CLIPS = ['Fighter_Dodge_Front_Seq', 'Fighter_Dodge_Front_R_45_Seq', 'Fighter_Dodge_R_Seq',
               'Fighter_Dodge_Back_R_45_Seq', 'Fighter_Dodge_Back_Seq', 'Fighter_Dodge_Back_L_45_Seq',
               'Fighter_Dodge_L_Seq', 'Fighter_Dodge_Front_L_45_Seq', 'Fighter_Dodge_to_Run_F_Seq']
travel = {}
for name in DODGE_CLIPS:
    sequence = unreal.load_asset(f'{MANNY}/{name}')
    assert sequence, name
    length = sequence.get_play_length()
    start = None
    worst = 0.0
    for step in range(9):
        pose = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'pelvis', length * step / 8, False).translation
        if start is None:
            start = (pose.x, pose.y)
        worst = max(worst, ((pose.x - start[0]) ** 2 + (pose.y - start[1]) ** 2) ** .5)
    travel[name] = round(worst, 1)
    assert worst < 25.0, (name, worst)
report['dodge_pelvis_travel_cm'] = travel
assert dodge.get_editor_property('speed') > 0 and dodge.get_editor_property('duration') > 0, 'dodge displacement'
report['dodge_displacement'] = {'speed': dodge.get_editor_property('speed'), 'duration': dodge.get_editor_property('duration'),
                                'play_rate': dodge.get_editor_property('play_rate')}

for field in ('hit_front_montage', 'hit_back_montage', 'hit_left_montage', 'hit_right_montage'):
    montage = profile.get_editor_property(field)
    assert montage and library.get_montage_slot(montage) == 'HitReactionSlot', field
for field in ('relaxed_movement', 'combat_movement'):
    clips = profile.get_editor_property(field)
    for array in ('walk_start', 'walk_stop', 'run_start', 'run_stop'):
        values = clips.get_editor_property(array)
        assert len(values) == 9 and all(values), (field, array, len(values))
    for jump in ('jump_start', 'jump_loop', 'jump_end'):
        assert clips.get_editor_property(jump), (field, jump)
report['state_clips'] = 'verified'
assert profile.get_editor_property('idle_to_combat') and profile.get_editor_property('combat_to_idle'), 'transitions'

# Damage volume: an arm-sized box on each fist. Both hands must be authored, otherwise half the
# punches in the combo cannot connect.
assert profile.get_editor_property('weapon_bone') == 'hand_r', str(profile.get_editor_property('weapon_bone'))
assert profile.get_editor_property('offhand_bone') == 'hand_l', str(profile.get_editor_property('offhand_bone'))
assert profile.get_editor_property('blade_length') >= 50.0, profile.get_editor_property('blade_length')
assert profile.get_editor_property('hit_half_width') >= 15.0, profile.get_editor_property('hit_half_width')
report['damage_box'] = {'lead': 'hand_r', 'off': 'hand_l',
                        'blade_length': profile.get_editor_property('blade_length'),
                        'hit_half_width': profile.get_editor_property('hit_half_width')}

bp = unreal.load_asset('/Game/Blueprints/BP_AscendFighter')
assert bp, 'player blueprint'
cdo = unreal.get_default_object(bp.generated_class())
component = cdo.get_component_by_class(unreal.AscendMeleeCombatComponent)
assert component.get_editor_property('profile') == profile, 'blueprint profile'
report['player_blueprint'] = bp.get_path_name()
report['status'] = 'verified'

Path(unreal.Paths.project_saved_dir(), 'FighterProfileVerification.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_PROFILE_VERIFIED')
