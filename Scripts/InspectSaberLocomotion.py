import unreal,json
from pathlib import Path
registry=unreal.AssetRegistryHelpers.get_asset_registry()
report={}
bp=unreal.load_asset('/Game/Characters/Mannequins/Animations/ABP_Manny')
deps=registry.get_dependencies('/Game/Characters/Mannequins/Animations/ABP_Manny',unreal.AssetRegistryDependencyOptions())
report['dependencies']=[str(d) for d in deps]
report['blendspaces']=[]
for path in deps:
    obj=unreal.load_asset(str(path))
    if isinstance(obj,unreal.BlendSpace):
        row={'path':str(path)}
        for prop in ['blend_parameters','sample_data','interpolation_param','target_weight_interpolation_speed_per_sec']:
            try: row[prop]=str(obj.get_editor_property(prop))
            except Exception as e: row[prop]=str(e)
        report['blendspaces'].append(row)
report['characters']=[]
for path in ['/Game/Blueprints/BP_AscendPlayerCharacter','/Game/Blueprints/AI/BP_Saber','/Game/Blueprints/AI/BP_Archer']:
    cdo=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    mesh=cdo.get_component_by_class(unreal.SkeletalMeshComponent)
    movement=cdo.get_component_by_class(unreal.CharacterMovementComponent)
    report['characters'].append({'path':path,'anim':str(mesh.get_editor_property('anim_class')),'speed':movement.get_editor_property('max_walk_speed')})
Path(unreal.Paths.project_saved_dir(),'SaberLocomotionInspection.json').write_text(json.dumps(report,indent=2))
