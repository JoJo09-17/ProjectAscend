import unreal
asset = unreal.load_asset('/Game/Blueprints/AbilitySystem/AbilitySets/AbilitySet_Player')
for index, entry in enumerate(asset.get_editor_property('granted_attribute_initializers')):
    tag = entry.get_editor_property('attribute_tag')
    name = None
    for field in ('tag_name', 'TagName'):
        try:
            name = tag.get_editor_property(field)
            break
        except Exception:
            continue
    print('[{}] tag={} base={}'.format(index, name, entry.get_editor_property('base_value')))
