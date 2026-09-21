import unreal,shutil
from pathlib import Path
root=Path(unreal.Paths.project_dir());src=root/'Content/Combat/FX/NS_EnemyImpact_Default.uasset';dest=root/'Saved/ProjectileCanvas/BeforeImpactBinding.uasset'
if not dest.exists():shutil.copy2(src,dest)
s=unreal.load_asset('/Game/Combat/FX/NS_EnemyImpact_Default')
assert unreal.AscendEnergyEditorLibrary.configure_projectile_canvas_capture(s)
for p in ['/Game/Combat/FX/NS_EnemyImpact_Default','/Game/FluidNinjaLive/FluidProjectile/WriteParticlesToPlayerCanvas']:
 assert unreal.EditorAssetLibrary.save_asset(p)
print('IMPACT_CAPTURE_CONFIGURED')
