"""Bind the hit-reaction MaterialController onto the enemy combat profiles.

Idempotent: only writes profiles whose property is empty, so hand-set values are kept.
"""
import unreal

DA = '/Game/Materials/DA_HitReact_Enemy'
TARGETS = ['/Game/Combat/Melee/Profiles/DA_Archer_Manny',
           '/Game/Combat/Melee/Profiles/DA_Saber_Manny']

hit_material = unreal.load_asset(DA)
assert hit_material, f'missing {DA}'

for path in TARGETS:
    profile = unreal.load_asset(path)
    assert profile, f'missing {path}'
    current = profile.get_editor_property('hit_reaction_material')
    if current:
        print('keeping existing binding on', path, '->', current.get_name())
        continue
    profile.set_editor_property('hit_reaction_material', hit_material)
    assert profile.get_editor_property('hit_reaction_material') == hit_material, f'write failed on {path}'
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile), f'save failed on {path}'
    print('bound', path, '->', hit_material.get_name())

for path in TARGETS:
    profile = unreal.load_asset(path)
    bound = profile.get_editor_property('hit_reaction_material')
    print('VERIFY', path, '->', bound.get_path_name() if bound else None)
print('HIT_REACT_BIND_DONE')
