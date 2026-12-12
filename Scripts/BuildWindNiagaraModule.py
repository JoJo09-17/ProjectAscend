"""Build the reusable wind-field Niagara module and attach it to GPU wind presets."""
import unreal

module = unreal.AscendWindNiagaraEditorLibrary.build_wind_force_module()
assert module, 'Wind Niagara module graph build failed'
print('WIND_MODULE', module.get_path_name())
for line in unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(module):
    print(line)
assert unreal.EditorAssetLibrary.save_loaded_asset(module, only_if_is_dirty=False)

for path in ('/Game/Combat/Wind/FX/NS_WindSwirlDust',
             '/Game/Combat/Wind/FX/NS_WindJet',
             '/Game/Combat/Wind/FX/NS_WindBurst',
             '/Game/ArtAsset/VFX/Niagara/NS_Fountain'):
    system = unreal.load_asset(path)
    assert system, path
    count = unreal.AscendWindNiagaraEditorLibrary.add_wind_force_module(system)
    print('WIND_MODULE_ATTACHED', path, count)
    # Existing module instances also need fresh GPU code after rebuilding the graph.
    for line in unreal.AscendWindNiagaraEditorLibrary.compile_wind_system(system):
        print(line)
        assert 'error=' in line and line.endswith('error='), line
    assert unreal.EditorAssetLibrary.save_loaded_asset(system, only_if_is_dirty=False)
