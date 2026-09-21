"""Apply the player-canvas projection to the energy projectile, preserving the stock modules."""
from pathlib import Path
import json
import shutil
import runpy
import unreal

root = Path(unreal.Paths.project_dir())
folder = '/Game/FluidNinjaLive/FluidProjectile/'
system = unreal.load_asset(folder + 'NS_Bonfire_Projectile')
assert system
backup = root / 'Saved/ProjectileCanvas/BeforeFix'
backup.mkdir(parents=True, exist_ok=True)
source = root / 'Content/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile.uasset'
if not (backup / source.name).exists():
    shutil.copy2(source, backup / source.name)
assert unreal.AscendEnergyEditorLibrary.configure_projectile_canvas_capture(system)
module = unreal.load_asset(folder + 'WriteParticlesToPlayerCanvas')
assert module
for asset in (module, system):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
lib = unreal.AscendEnergyEditorLibrary
out = root / 'Saved/ProjectileCanvas'
(out / 'projection.txt').write_text('\n'.join(lib.describe_niagara_script_graph(module)), encoding='utf-8')
writer = unreal.load_asset('/Game/FluidNinjaLive/Core/Niagara/Modules/WriteGridToRenderTargetBasic')
(out / 'rt_writer.txt').write_text('\n'.join(lib.describe_niagara_script_graph(writer)), encoding='utf-8')
(out / 'shader.hlsl').write_text(lib.get_niagara_gpu_shader_text(system), encoding='utf-8')
report = {'writers': list(lib.describe_system_write_calls(system)),
          'parameters': [str(p) for p in unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(system)]}
profile = unreal.load_asset('/Game/Combat/Energy/DA_EnergyDrop')
profile_source = root / 'Content/Combat/Energy/DA_EnergyDrop.uasset'
if not (backup / profile_source.name).exists():
    shutil.copy2(profile_source, backup / profile_source.name)
profile.set_editor_property('orb_niagara_system', system)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile, only_if_is_dirty=False)
report['drop_system'] = str(profile.get_editor_property('orb_niagara_system'))
(out / 'setup.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
unreal.log('PROJECTILE_CANVAS_SETUP ' + json.dumps(report))
# Keep the shared Ninja accumulation protocol and player consumer paired.
runpy.run_path(str(root / 'Scripts/SetupProjectileSignedVelocity.py'))
