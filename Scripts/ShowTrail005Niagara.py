import unreal
root = '/Game/TrailMaster/Particle/Trail/Trail_001-010/Trail_005/'
assets = [root + name + '_Converted' for name in ('P_Particle_005', 'P_Trail_005')]
unreal.EditorAssetLibrary.sync_browser_to_objects(assets)
for path in assets:
    assert isinstance(unreal.load_asset(path), unreal.NiagaraSystem)
print('TRAIL_NIAGARA_READY', assets)
