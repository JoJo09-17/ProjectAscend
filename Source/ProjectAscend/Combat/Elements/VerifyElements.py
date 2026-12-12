"""Editor-side check that existing Blueprint characters inherit the shared component."""
import unreal

profile = unreal.load_asset('/Game/Combat/Elements/DA_Elements')
assert isinstance(profile, unreal.AscendElementProfile)
checked = []
for path in unreal.EditorAssetLibrary.list_assets('/Game/Blueprints', recursive=True):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if not isinstance(asset, unreal.Blueprint):
        continue
    cls = asset.generated_class()
    if cls is None:
        continue
    cdo = unreal.get_default_object(cls)
    if not isinstance(cdo, unreal.AscendCharacterBase):
        continue
    elements = cdo.get_editor_property('elements')
    assert isinstance(elements, unreal.AscendElementComponent), path
    checked.append(path)
assert checked, 'No character Blueprints were checked'
print('ELEMENT_COMPONENT_BLUEPRINTS: ' + str(checked))
print('ELEMENT_INITIAL_AFFINITY: ' + str(profile.get_editor_property('initial_affinity')))
