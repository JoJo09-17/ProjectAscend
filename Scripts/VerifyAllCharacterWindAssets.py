"""Validate all saved character wind bindings and their actual skeleton sample points."""
import json
from pathlib import Path
import unreal

rows = []
registry = unreal.AssetRegistryHelpers.get_asset_registry()
for data in sorted(registry.get_assets_by_path('/Game/Blueprints', recursive=True), key=lambda data: str(data.asset_name)):
    if not str(data.asset_name).startswith('BP_'):
        continue
    bp = data.get_asset()
    if not isinstance(bp, unreal.Blueprint) or not bp.generated_class():
        continue
    path = bp.get_path_name()
    actor = unreal.get_default_object(bp.generated_class())
    if not isinstance(actor, unreal.AscendCharacterBase):
        continue
    wind = actor.get_component_by_class(unreal.AscendCharacterWindComponent)
    assert wind, path
    profile = wind.get_editor_property('profile')
    if isinstance(actor, unreal.AscendDummyEnemy):
        assert profile is None, ('Dummy enabled unexpectedly', path)
        rows.append({'blueprint': path, 'excluded': True})
        print('ALL_CHARACTER_WIND_DUMMY_EXCLUDED', bp.get_name())
        continue
    assert profile and profile.get_editor_property('enabled'), path
    response = profile.get_editor_property('default_motor')
    assert response and response.get_editor_property('motion_response') > 0, path
    sources = profile.get_editor_property('motion_sources')
    assert len(sources) == 1, path
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    assert mesh and mesh.get_editor_property('skeletal_mesh_asset'), path
    for source in sources:
        assert source.get_editor_property('radius_scale') > 0, path
        if not source.get_editor_property('use_weapon_transform'):
            assert mesh.does_socket_exist(source.get_editor_property('bone')), (path, source.get_editor_property('bone'))
    rows.append({'blueprint': path, 'profile': profile.get_path_name(), 'sources': len(sources)})
    print('ALL_CHARACTER_WIND_ASSET_OK', bp.get_name(), profile.get_name(), len(sources))
assert len(rows) == 17 and sum(bool(r.get('excluded')) for r in rows) == 1, rows
Path(unreal.Paths.project_saved_dir(), 'AllCharacterWindAssets.json').write_text(json.dumps(rows, indent=2))
print('ALL_CHARACTER_WIND_ASSETS_PASS', 16)
