"""Validate DA propagation with 512 GPU particles in the real SkyCity encounter.

Run via Scripts/RunEditorPython.py. Reuses the terrain, launch and cut fixture;
the authored particle count is restored and saved when PIE finishes or fails.
The report requires visual review of the main-viewport screenshots.
"""
import ast,json,unreal
from pathlib import Path
source_path=Path(unreal.Paths.project_dir(),'Scripts/VerifySlimeSkyCityPIE.py')
source=source_path.read_text(encoding='utf-8-sig').replace("'SlimeSkyCityPIE.json'","'SlimeFluidDABudget512.json'")
tree=ast.parse(source)
namespace={'__name__':'_slime_fluid_budget_fixture'}
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,(ast.Import,ast.ImportFrom,ast.FunctionDef,ast.ClassDef))],type_ignores=[]),str(source_path),'exec'),namespace)
class FluidBudgetCheck(namespace['SlimeSkyCityCheck']):
 def __init__(self):
  self.profile=unreal.load_asset('/Game/Characters/Enemies/Configuration/DA_Slime')
  self.previous_count=self.profile.get_editor_property('particle_count')
  self.profile.set_editor_property('particle_count',512)
  super().__init__()
 def sample(self,actor,full=True):
  row=super().sample(actor,full)
  sim=actor.get_component_by_class(unreal.SlimeSimulationComponent)
  if full:
   assert row['gpu']['particles']==512,'DA particle budget did not reach real GPU particles'
   fields=['sim_scale','gravity','viscosity_strength','concentration','rest_height','upward_restore','core_fraction','core_impulse_resistance','threshold','use_anisotropic','collider_friction','landing_squash_strength','landing_settle_duration','spread_concentration','spread_recover_duration','max_body_height_world','min_fragment_cells','split_cooldown','cut_plane_width']
   row['fluid_settings']={k:sim.get_editor_property(k) for k in fields}
   for k,v in row['fluid_settings'].items():assert v==self.profile.get_editor_property(k),'DA field not propagated: '+k
  return row
 def close(self,error=None):
  try:super().close(error)
  finally:
   self.profile.set_editor_property('particle_count',self.previous_count)
   assert unreal.EditorAssetLibrary.save_loaded_asset(self.profile)
   unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([self.profile])
unreal._slime_fluid_budget_check=FluidBudgetCheck()
