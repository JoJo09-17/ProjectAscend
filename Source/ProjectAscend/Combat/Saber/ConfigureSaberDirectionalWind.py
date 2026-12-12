"""Put a generic downward Directional Wind window on Saber's landing attack."""
import unreal,json
from pathlib import Path

skill=unreal.load_asset('/Game/Combat/Saber/Skills/Spin/DA_Saber_Spin')
assert skill and len(skill.stages)==4
name='DA_DirectionalWind_Downward';root='/Game/Combat/Wind'
motor=unreal.load_asset(root+'/'+name)
if not motor:
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.AscendWindMotorProfile)
    motor=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,root,unreal.AscendWindMotorProfile,factory)
    for key,value in dict(motor_type=unreal.AscendWindMotorType.DIRECTIONAL,shape=unreal.AscendWindMotorShape.BOX,
                          box_extent=unreal.Vector(350,220,220),strength=12000,edge_falloff=.3).items():motor.set_editor_property(key,value)
assert motor.get_editor_property('motor_type')==unreal.AscendWindMotorType.DIRECTIONAL
montage=skill.stages[3].montage
assert unreal.AscendMeleeEditorLibrary.set_directional_wind_window(montage,.02,.16,motor,unreal.Vector(0,0,-1),unreal.Vector(0,0,100),True)
skill.set_editor_property('finisher_wind',None) # Replaces only the old radial wind, not damage or enemy knockback.
for asset in [motor,montage,skill]:assert unreal.EditorAssetLibrary.save_loaded_asset(asset,False)
report={'status':'configured','notify':'Directional Wind','montage':montage.get_path_name(),'profile':motor.get_path_name(),
        'start':.02,'duration':.16,'direction':[0,0,-1],'world_space_direction':True,'actor_offset':[0,0,100]}
Path(unreal.Paths.project_saved_dir(),'SaberDirectionalWind.json').write_text(json.dumps(report,indent=2))
print('DIRECTIONAL_WIND_CONFIGURED',report)
