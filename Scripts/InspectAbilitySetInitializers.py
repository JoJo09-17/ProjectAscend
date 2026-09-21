"""Report which attribute initializers an ability set carries (mana is initialized this way)."""
import unreal

for path in ('/Game/Blueprints/AbilitySystem/AbilitySets/AbilitySet_Player', '/Game/Blueprints/AbilitySystem/AbilitySets/AbilitSet_Dummy'):
    asset = unreal.load_asset(path)
    if not asset:
        print('{} = missing'.format(path))
        continue
    print('=== {} ({}) ==='.format(path, asset.get_class().get_name()))
    for prop in ('granted_gameplay_abilities', 'granted_gameplay_effects', 'granted_attribute_sets',
                 'attribute_initializers', 'abilities', 'gameplay_effects', 'attribute_sets'):
        try:
            value = asset.get_editor_property(prop)
        except Exception:
            continue
        if isinstance(value, (list, tuple)):
            print('  {}.count = {}'.format(prop, len(value)))
            for entry in value:
                details = []
                for field in ('attribute_tag', 'base_value', 'b_override_current_value', 'current_value',
                              'gameplay_effect', 'effect_level', 'attribute_set', 'ability'):
                    try:
                        details.append('{}={}'.format(field, entry.get_editor_property(field)))
                    except Exception:
                        pass
                print('    {}'.format(', '.join(details) if details else entry))
        else:
            print('  {} = {}'.format(prop, value))
