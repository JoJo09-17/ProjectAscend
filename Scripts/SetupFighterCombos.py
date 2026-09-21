"""Author the Fighter's light (Combo_05) and heavy (Combo_02) chains and wire the profile."""
import unreal, json
from pathlib import Path

ROOT = '/Game/Combat/Fighter'
MANNY = ROOT + '/Manny'
MONTAGES = ROOT + '/Montages'
SOURCE_ROOT = '/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence'
source_mesh = unreal.load_asset('/Game/ArtAsset/Animations/Fighter_Animations/Mannequin/Character/Mesh/SK_Mannequin')
target_mesh = unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
rtg = unreal.load_asset(ROOT + '/Rigs/RTG_Fighter_Manny')
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Fighter_Manny')
assert source_mesh and target_mesh and rtg and profile
target_skeleton = target_mesh.get_editor_property('skeleton')
tools = unreal.AssetToolsHelpers.get_asset_tools()
library = unreal.AscendMeleeEditorLibrary

# The Saber chain's authored windows are the known-good timing for this rig, but the Fighter's
# jabs are much shorter, so each stage scales them by the clip length ratio instead of copying
# absolute seconds (which would push the combo transition past half of a short clip).
SABER_WINDOWS = [(.10, .27), (.13, .48), (.10, .22), (.17, .40)]
SABER_LENGTHS = [1.583, 1.750, 1.867, 1.817]
report = {'sequences': [], 'montages': [], 'status': 'pending'}


def retarget_attack(relative):
    path = SOURCE_ROOT + '/' + relative
    original = unreal.load_asset(path)
    assert original, path
    destination = MANNY + '/Fighter_' + original.get_name()
    sequence = unreal.load_asset(destination)
    if not sequence:
        results = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [unreal.EditorAssetLibrary.find_asset_data(path)], source_mesh, target_mesh, rtg,
            prefix='Fighter_', include_referenced_assets=False, overwrite_existing_files=False)
        assert len(results) == 1, path
        sequence = results[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(sequence.get_path_name(), destination)
        # Attacks keep their authored travel: move it out of the pelvis into root motion.
        assert library.bake_pelvis_root_motion(sequence)
        sequence.set_editor_property('enable_root_motion', True)
        sequence.set_editor_property('force_root_lock', True)
    assert sequence.get_editor_property('skeleton') == target_skeleton, path
    unreal.EditorAssetLibrary.save_loaded_asset(sequence, only_if_is_dirty=False)
    report['sequences'].append({'source': path, 'target': sequence.get_path_name()})
    return sequence


def author_chain(label, sources, damage, play_rate, feedback_scale):
    attacks = []
    for index, relative in enumerate(sources):
        sequence = retarget_attack(relative)
        name = f'AM_Manny_Fighter_{label}_{str(index + 1).zfill(2)}'
        path = f'{MONTAGES}/{name}'
        montage = unreal.load_asset(path)
        if not montage:
            factory = unreal.AnimMontageFactory()
            factory.set_editor_property('source_animation', sequence)
            factory.set_editor_property('target_skeleton', sequence.get_editor_property('skeleton'))
            montage = tools.create_asset(name, MONTAGES, unreal.AnimMontage, factory)
        assert library.set_montage_slot(montage, 'MeleeSlot')
        length = montage.get_play_length()
        scale = length / SABER_LENGTHS[index]
        start, duration = SABER_WINDOWS[index][0] * scale, SABER_WINDOWS[index][1] * scale
        start = min(max(start, .04), max(length - .1, .04))
        duration = min(duration, max(length - start - .02, .06))
        assert library.set_melee_window(montage, start, duration)
        for key in ('blend_in', 'blend_out'):
            blend = montage.get_editor_property(key)
            blend.set_editor_property('blend_time', .10)
            montage.set_editor_property(key, blend)
        unreal.EditorAssetLibrary.save_loaded_asset(montage, only_if_is_dirty=False)
        attack = unreal.AscendMeleeAttack()
        attack.set_editor_property('montage', montage)
        attack.set_editor_property('damage', damage[index])
        attack.set_editor_property('damage_multiplier', 1.0)
        attack.set_editor_property('play_rate', play_rate)
        attack.set_editor_property('hit_feedback_scale', feedback_scale)
        attacks.append(attack)
        report['montages'].append({'montage': montage.get_path_name(), 'length': round(length, 3),
                                   'hit_start': round(start, 3), 'hit_end': round(start + duration, 3),
                                   'damage': damage[index]})
    return attacks


lights = author_chain('Light', [f'20_Combo_05/combo_05-{i}_Seq' for i in range(1, 5)],
                      [12.0, 14.0, 18.0, 22.0], 1.0, 1.0)
heavies = author_chain('Heavy', [f'09_Combo_02/Combo_02-{i}_Seq' for i in range(1, 5)],
                       [18.0, 22.0, 26.0, 34.0], .9, 1.2)

profile.set_editor_property('light_attacks', lights)
profile.set_editor_property('heavy_attacks', heavies)
# Unarmed reach: the fist is the damage volume, so the "blade" is a short box on the hand.
profile.set_editor_property('weapon_bone', 'hand_r')
profile.set_editor_property('weapon_offset', unreal.Transform())
profile.set_editor_property('blade_base_offset', unreal.Vector(0, 0, 0))
profile.set_editor_property('blade_rotation', unreal.Rotator(0, 0, 0))
profile.set_editor_property('blade_length', 34.0)
profile.set_editor_property('hit_half_width', 12.0)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)

# A second player archetype: same player character, Fighter profile and animations.
player_path = '/Game/Blueprints/BP_AscendPlayerCharacter'
fighter_bp_path = '/Game/Blueprints/BP_AscendFighter'
bp = unreal.load_asset(fighter_bp_path)
if not bp:
    assert unreal.EditorAssetLibrary.duplicate_asset(player_path, fighter_bp_path)
    bp = unreal.load_asset(fighter_bp_path)
cdo = unreal.get_default_object(bp.generated_class())
cdo.get_component_by_class(unreal.AscendMeleeCombatComponent).set_editor_property('profile', profile)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp, only_if_is_dirty=False)

report.update({'status': 'complete', 'profile': profile.get_path_name(), 'player_blueprint': bp.get_path_name(),
               'light_count': len(lights), 'heavy_count': len(heavies)})
Path(unreal.Paths.project_saved_dir(), 'FighterCombosSetup.json').write_text(json.dumps(report, indent=2))
unreal.log('FIGHTER_COMBOS_CONFIGURED')
