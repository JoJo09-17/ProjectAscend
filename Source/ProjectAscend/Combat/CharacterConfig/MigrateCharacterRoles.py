"""One-time migration from the pre-build snapshot into typed player/enemy assets."""
import json
from pathlib import Path
import unreal

saved = Path(unreal.Paths.project_saved_dir())
baseline = json.loads((saved/'CharacterRoleSplitBefore.json').read_text(encoding='utf-8'))
assets = unreal.EditorAssetLibrary
player_fields = set('player3c_profile input_mapping smooth_camera_follow camera_collision camera_follow_speed camera_follow_max_distance camera_arm_length camera_fov'.split())
enemy_fields = {'dragon_profile', 'emissary_profile'}
mapping = {}
report = {'profiles': [], 'blueprints': [], 'maps': []}

def create(old_path, role):
    key = (old_path, role)
    if key in mapping:
        return mapping[key]
    old_name = old_path.split('.')[-1].removeprefix('DA_Character_')
    name = {'AscendPlayerCharacter': 'Saber', 'AscendFighter': 'Fighter'}.get(old_name, old_name)
    folder = '/Game/Characters/Players/Configuration' if role == 'player' else '/Game/Characters/Enemies/Configuration'
    name = ('DA_Player_' if role == 'player' else 'DA_Enemy_') + name
    cls = unreal.AscendPlayerCharacterProfile if role == 'player' else unreal.AscendEnemyCharacterProfile
    target = unreal.load_asset(folder+'/'+name)
    if not target:
        factory = unreal.DataAssetFactory(); factory.set_editor_property('data_asset_class', cls)
        target = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)
    assert isinstance(target, cls)
    for field, record in baseline['profiles'][old_path].items():
        if field in (enemy_fields if role == 'player' else player_fields):
            continue
        if 'object' in record:
            value = unreal.load_object(None, record['object'])
            assert value, record
        elif 'struct' in record:
            value = target.get_editor_property(field)
            value.import_text(record['struct'])
        elif 'enum' in record:
            value = getattr(unreal.AscendElement, record['enum'])
        else:
            value = record['value']
        target.set_editor_property(field, value)
    assert assets.save_loaded_asset(target, False)
    mapping[key] = target
    report['profiles'].append({'old': old_path, 'new': target.get_path_name(), 'role': role})
    return target

def apply(actor, binding):
    if not binding['profile']:
        return
    role = binding['role']
    assert isinstance(actor, unreal.AscendPlayerCharacter if role == 'player' else unreal.AscendEnemyCharacter)
    profile = create(binding['profile'], role)
    actor.modify()
    actor.set_editor_property('player_profile' if role == 'player' else 'enemy_profile', profile)
    assert actor.apply_character_profile()
    assert actor.get_resolved_character_profile() == profile

# Parents first so child compilation cannot propagate an unmigrated parent default.
items = sorted(baseline['blueprints'].items(), key=lambda item:
    (0 if item[0].split('.')[-1] in ['BP_AscendEnemy', 'BP_AscendPlayerCharacter'] else 1, item[0]))
for path, binding in items:
    bp = unreal.load_asset(path)
    cdo = unreal.get_default_object(assets.load_blueprint_class(path))
    apply(cdo, binding)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert assets.save_loaded_asset(bp, False)
    report['blueprints'].append({'asset': path, 'role': binding['role']})

# Archer is a playable profession too. Start with player settings, never the AI Archer config.
archer_path = '/Game/Characters/Players/Configuration/DA_Player_Archer'
archer = unreal.load_asset(archer_path)
if not archer:
    archer = assets.duplicate_asset('/Game/Characters/Players/Configuration/DA_Player_Saber', archer_path)
assert isinstance(archer, unreal.AscendPlayerCharacterProfile)
archer.set_editor_property('combat_profile', unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny'))
archer.set_editor_property('wind_profile', unreal.load_asset('/Game/Combat/Wind/DA_ArcherWindOutput'))
assert assets.save_loaded_asset(archer, False)
for name in ['Saber', 'Archer']:
    path = '/Game/Blueprints/BP_Ascend'+name
    bp = unreal.load_asset(path)
    if not bp:
        bp = assets.duplicate_asset('/Game/Blueprints/BP_AscendPlayerCharacter', path)
    cdo = unreal.get_default_object(assets.load_blueprint_class(path))
    assert isinstance(cdo, unreal.AscendPlayerCharacter)
    cdo.set_editor_property('player_profile', unreal.load_asset('/Game/Characters/Players/Configuration/DA_Player_'+name))
    assert cdo.apply_character_profile()
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert assets.save_loaded_asset(bp, False)

for path, bindings in baseline['maps'].items():
    assert unreal.EditorLoadingAndSavingUtils.load_map(path)
    actors = {a.get_name(): a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()}
    for name, binding in bindings.items():
        assert name in actors
        apply(actors[name], binding)
        report['maps'].append({'map': path, 'actor': name, 'role': binding['role']})
    assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
assert unreal.EditorLoadingAndSavingUtils.load_map(baseline['original_map'])
(saved/'CharacterRoleSplitMigration.json').write_text(json.dumps(report, indent=2))
print('CHARACTER_ROLES_MIGRATED', len(report['blueprints']), len(report['profiles']))
