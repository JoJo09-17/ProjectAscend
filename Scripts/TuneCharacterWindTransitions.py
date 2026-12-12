"""Enable continuous character wind transitions without replacing source/skill tuning."""
import json
from pathlib import Path
import unreal

L = unreal.EditorAssetLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
report = []
for path in L.list_assets('/Game/Combat/Wind', recursive=True, include_folder=False):
    profile = L.load_asset(path)
    if not isinstance(profile, unreal.AscendCharacterWindProfile):
        continue
    if L.get_metadata_tag(profile, 'MotionWindTransitions') != 'v1':
        profile.modify()
        # Migrate the previously shipped raw/enabled-fast defaults; keep custom rates.
        rate = profile.get_editor_property('velocity_smoothing_rate')
        if abs(rate) < .001 or abs(rate - 12.0) < .001:
            profile.set_editor_property('velocity_smoothing_rate', 8.0)
        profile.set_editor_property('velocity_release_rate', 6.0)
        profile.set_editor_property('minimum_speed_blend_range', 60.0)
        L.set_metadata_tag(profile, 'MotionWindTransitions', 'v1')
        assert L.save_loaded_asset(profile, False)
    report.append({'path': path, **{name: profile.get_editor_property(name) for name in
        ('velocity_smoothing_rate', 'velocity_release_rate', 'minimum_speed_blend_range', 'combat_only')}})
assert len(report) >= 7
Path(unreal.Paths.project_saved_dir(), 'CharacterWindTransitionProfiles.json').write_text(
    json.dumps(report, indent=2), encoding='utf-8')
print('CHARACTER_WIND_TRANSITIONS_CONFIGURED', json.dumps(report))
