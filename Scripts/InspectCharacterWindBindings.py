"""Read character Blueprint defaults and report continuous motion-wind bindings."""
import unreal

configured = missing = 0
registry = unreal.AssetRegistryHelpers.get_asset_registry()
for data in registry.get_assets_by_path('/Game/Blueprints', recursive=True):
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
    profile = wind.get_editor_property('profile') if wind else None
    enabled = profile and profile.get_editor_property('enabled')
    sources = profile.get_editor_property('motion_sources') if profile else []
    ready = bool(enabled and sources)
    configured += int(ready)
    missing += int(not ready)
    print('CHARACTER_WIND_BINDING', path, 'enabled', ready,
          'profile', profile.get_path_name() if profile else None, 'sources', len(sources))
print('CHARACTER_WIND_BINDING_TOTAL', 'configured', configured, 'missing', missing)
