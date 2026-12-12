"""Remove the dedicated Katana Niagara notify track; preserve source VFX assets."""
import json
from pathlib import Path
import unreal

lib = unreal.AnimationLibrary
systems = {unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/' + name)
           for name in ('NS_Katana_LightAttack_001', 'NS_Katana_Trail')}
assert None not in systems
montages = {}
for path in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny', '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
    profile = unreal.load_asset(path)
    assert profile
    entries = [a.montage for a in list(profile.light_attacks) + list(profile.heavy_attacks)]
    for prop in ('saber_skill1', 'saber_skill2', 'saber_ultimate'):
        skill = profile.get_editor_property(prop)
        if skill:
            entries += [s.montage for s in skill.stages if s.montage]
    montages.update({m.get_path_name(): m for m in entries if m})

report = {'montages': [], 'removed_notifies': 0}
def is_target(event):
    return (isinstance(event.notify_state_class, unreal.AnimNotifyState_TimedNiagaraEffect)
            and event.notify_state_class.get_editor_property('template') in systems)

for path, montage in montages.items():
    events = list(lib.get_animation_notify_events(montage))
    track_names = list(lib.get_animation_notify_track_names(montage))
    track = 'Katana Niagara'
    owned = [e for e in events if is_target(e)]
    has_track = track in [str(n) for n in track_names]
    if not owned and not has_track:
        continue
    names = {str(e.notify_name) for e in owned}
    assert all(is_target(e) for e in events if str(e.notify_name) in names), path
    for name in names:
        lib.remove_animation_notify_events_by_name(montage, name)
    if has_track and not list(lib.get_animation_notify_events_for_track(montage, track)):
        lib.remove_animation_notify_track(montage, track)
    removed = len(owned)
    remaining = list(lib.get_animation_notify_events(montage))
    assert len(remaining) == len(events) - len(owned), path
    assert not any(isinstance(e.notify_state_class, unreal.AnimNotifyState_TimedNiagaraEffect)
                   and e.notify_state_class.get_editor_property('template') in systems for e in remaining), path
    assert unreal.EditorLoadingAndSavingUtils.save_packages([montage.get_outer()], False)
    report['montages'].append(path)
    report['removed_notifies'] += removed
report['verified_montages'] = len(montages)
report['remaining_target_notifies'] = sum(
    is_target(e) for montage in montages.values() for e in lib.get_animation_notify_events(montage))
assert report['remaining_target_notifies'] == 0
Path(unreal.Paths.project_saved_dir(), 'SaberKatanaNiagaraRemoval.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('KATANA_NIAGARA_REMOVED', len(report['montages']), report['removed_notifies'])
