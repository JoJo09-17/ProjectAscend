import unreal
asset = unreal.load_asset('/Game/Environment/DA_Environment')
assert asset, 'Missing DA_Environment'
keys = ('fire_heat_per_second', 'ignition_heat', 'enable_fire_spread')
print('IGNITION_BEFORE', {k: asset.get_editor_property(k) for k in keys})
asset.set_editor_property('fire_heat_per_second', 1000.0)
asset.set_editor_property('ignition_heat', 1.0)
asset.set_editor_property('enable_fire_spread', False)
assert unreal.EditorAssetLibrary.save_loaded_asset(asset), 'Failed to save environment profile'
print('IGNITION_SAVED', {k: asset.get_editor_property(k) for k in keys})
# A single contact frame exceeds the ignition threshold at common gameplay frame rates.
for fps in (30, 60, 120, 240):
    heat = min(10.0, asset.get_editor_property('fire_heat_per_second') / fps)
    assert heat >= asset.get_editor_property('ignition_heat')
    print('SINGLE_CONTACT_FRAME', fps, heat)
