import unreal, json
from pathlib import Path
s = unreal.load_asset('/Game/Combat/FX/NS_AttackMelee_001')
lines = list(unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(s))
deps = unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(s.get_outer().get_path_name(), unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
report = {'graph': lines, 'dependencies': [str(d) for d in deps], 'parameters': [str(n) for n in unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(s)]}
Path(unreal.Paths.project_saved_dir(), 'Light01ModelFXInspection.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('INSPECTION', report)
