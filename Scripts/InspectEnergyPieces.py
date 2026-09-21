"""Inventory the pieces an elemental-energy feature has to plug into: attribute defaults,
ability/effect assets, blueprints and the gamepad input actions that already exist."""
import unreal

report = {}

attr = unreal.get_default_object(unreal.AscendAttributeSet)
report['mana_default'] = attr.get_editor_property('mana').get_editor_property('base_value')
report['max_mana_default'] = attr.get_editor_property('max_mana').get_editor_property('base_value')

for folder in ('/Game/AbilitySystem', '/Game/Combat/Abilities', '/Game/Blueprints', '/Game/UI'):
    try:
        names = unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False)
    except Exception as error:
        report['list' + folder] = str(error)
        continue
    report['assets' + folder] = sorted(name.split('.')[-1] for name in names)[:60]

report['input_actions'] = sorted(
    name.split('.')[-1] for name in unreal.EditorAssetLibrary.list_assets('/Game/Input/Actions', recursive=False))
report['input_contexts'] = sorted(
    name.split('.')[-1] for name in unreal.EditorAssetLibrary.list_assets('/Game/Input', recursive=False))

# Which gameplay effects the player can be given: mana cost lives in a modifier magnitude calculation.
for path in ('/Game/AbilitySystem/GE_ManaCost', '/Game/AbilitySystem/GE_EnergyAbsorb'):
    report['exists' + path] = unreal.EditorAssetLibrary.does_asset_exist(path)

for key, value in report.items():
    print('{}={}'.format(key, value))
