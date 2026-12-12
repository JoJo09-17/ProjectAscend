"""Add one elemental emissary to each authored Sky City combat recipe."""
import unreal


def configure_emissaries(config):
    elements = {
        'BladeRing': 'Wind', 'BowPatrol': 'Thunder', 'SwordPatrol': 'Earth',
        'MixedWatch': 'Water', 'RangedEscort': 'Fire',
    }
    slime = unreal.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/AI/BP_Slime')
    assert slime
    encounters = list(config.encounters)
    found = set()
    changed = False
    for encounter in encounters:
        key = str(encounter.encounter_id)
        if key not in elements:
            continue
        found.add(key)
        enemy = unreal.EditorAssetLibrary.load_blueprint_class(
            '/Game/Blueprints/AI/Emissaries/BP_Emissary_' + elements[key])
        assert enemy
        entries = list(encounter.monsters)
        if any(entry.monster_class == enemy for entry in entries):
            continue
        # Prefer a standalone spawn so the authored offset and scatter survive.
        sources = [entry for entry in entries if entry.monster_class == slime and entry.count > 0]
        if not sources:
            raise ValueError('Missing slime spawn in ' + key)
        source = min(sources, key=lambda entry: entry.count)
        if source.count == 1:
            source.set_editor_property('monster_class', enemy)
        else:
            escort = source.copy()
            escort.set_editor_property('count', 1)
            escort.set_editor_property('monster_class', enemy)
            source.set_editor_property('count', source.count - 1)
            entries.append(escort)
        encounter.set_editor_property('monsters', entries)
        changed = True
    assert found == set(elements), 'Missing encounters: ' + str(set(elements) - found)
    if changed:
        with unreal.ScopedEditorTransaction('Configure Sky City elemental encounters'):
            config.modify()
            config.set_editor_property('encounters', encounters)
    return changed


if __name__ == '__main__':
    assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
    config = unreal.load_asset('/Game/SkyCity/DA_SkyCity')
    if configure_emissaries(config):
        assert unreal.EditorAssetLibrary.save_loaded_asset(config)
