"""Author both Katana systems on existing Saber attack windows."""
import json
from pathlib import Path
import unreal

profile = unreal.load_asset(getattr(unreal, '_katana_binding_profile_path', '/Game/Combat/Melee/Profiles/DA_Saber_Manny'))
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.AscendCharacterBase):
        combat = actor.get_component_by_class(unreal.AscendMeleeCombatComponent)
        assert not combat or combat.profile != profile, 'Do not edit montages used by the current PIE session'
systems = [unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/' + n)
           for n in ('NS_Katana_LightAttack_001', 'NS_Katana_Trail')]
assert all(isinstance(s, unreal.NiagaraSystem) for s in systems)
attachment = profile.weapon_attachments[0]
blade = unreal.Transform()
blade.rotation = profile.blade_rotation.quaternion()
blade.translation = profile.blade_base_offset
blade.translation = unreal.MathLibrary.transform_location(blade, unreal.Vector(profile.blade_length * .5, 0, 0))
relative = unreal.MathLibrary.compose_transforms(blade, attachment.offset)
montages = {}
for chain in ('light_attacks', 'heavy_attacks'):
    for attack in profile.get_editor_property(chain):
        montages[attack.montage.get_path_name()] = attack.montage
for prop in ('saber_skill1', 'saber_skill2', 'saber_ultimate'):
    skill = profile.get_editor_property(prop)
    if skill:
        for stage in skill.stages:
            if stage.montage:
                montages[stage.montage.get_path_name()] = stage.montage
lib = unreal.AnimationLibrary
track = 'Katana Niagara'
report = []
for path, montage in montages.items():
    windows = [(lib.get_anim_notify_event_trigger_time(e), lib.get_anim_notify_event_duration(e))
               for e in lib.get_animation_notify_events(montage)
               if isinstance(e.notify_state_class, unreal.AscendMeleeWindow)]
    if not windows:
        continue  # Non-attacking skill windup/recovery stages have no blade FX.
    if track in [str(n) for n in lib.get_animation_notify_track_names(montage)]:
        lib.remove_animation_notify_events_by_track(montage, track)
    else:
        lib.add_animation_notify_track(montage, track, unreal.LinearColor(1, .4, .1, 1))
    for start, duration in windows:
        assert duration > 0
        for system in systems:
            state = lib.add_animation_notify_state_event(montage, track, start, duration, unreal.AnimNotifyState_TimedNiagaraEffect)
            state.set_editor_property('template', system)
            state.set_editor_property('socket_name', attachment.bone)
            state.set_editor_property('location_offset', relative.translation)
            state.set_editor_property('rotation_offset', relative.rotation.rotator())
            state.set_editor_property('scale', unreal.Vector(1, 1, 1))
            state.set_editor_property('destroy_at_end', False)
            state.set_editor_property('apply_rate_scale_as_time_dilation', True)
    assert unreal.EditorLoadingAndSavingUtils.save_packages([montage.get_outer()], False)
    states = [e.notify_state_class for e in lib.get_animation_notify_events(montage)
              if isinstance(e.notify_state_class, unreal.AnimNotifyState_TimedNiagaraEffect)
              and e.notify_state_class.get_editor_property('template') in systems]
    assert len(states) == len(windows) * 2
    report.append({'montage': path, 'windows': windows, 'niagara_notifies': len(states)})
Path(unreal.Paths.project_saved_dir(), 'SaberKatanaNiagaraBinding_' + profile.get_name() + '.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('SABER_KATANA_NIAGARA_BOUND', len(report), 'montages', sum(r['niagara_notifies'] for r in report), 'notifies', relative)
