"""Read back migrated BPs and compare their settings with the pre-migration baseline."""
import unreal,json
from pathlib import Path
before=json.loads(Path(unreal.Paths.project_saved_dir(),'CharacterConfigBefore.json').read_text(encoding='utf-8'))
def path(v):return v.get_path_name() if v else None
count=0
for bp,d in before['blueprints'].items():
    cdo=unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(bp))
    p=cdo.get_editor_property('character_profile')
    assert p,(bp,'missing profile')
    assert len(cdo.get_components_by_class(unreal.AscendEnergyComponent))==1,bp
    e=cdo.get_component_by_class(unreal.AscendElementComponent)
    assert e==cdo.get_component_by_class(unreal.AscendEnergyComponent),bp
    assert path(p.get_editor_property('combat_profile'))==d['combat_profile'],bp
    for key,val in d['energy'].items():
        actual=e.get_editor_property(key)
        assert (path(actual) if key=='energy_profile' else actual)==val,(bp,key,val,actual)
    assert path(e.get_editor_property('profile'))==d['element_profile'],bp
    assert path(cdo.get_component_by_class(unreal.AscendCharacterWindComponent).get_editor_property('profile'))==d['wind_profile'],bp
    for key,val in d['actor'].items():assert path(cdo.get_editor_property(key))==val,(bp,key)
    for key,val in d['movement'].items():
        actual=cdo.get_component_by_class(unreal.CharacterMovementComponent).get_editor_property(key)
        assert abs(actual-val)<.001,(bp,key,val,actual)
    f=cdo.get_component_by_class(unreal.AscendCombatFeedbackComponent)
    for key,val in d['feedback'].items():assert abs(f.get_editor_property(key)-val)<.001,(bp,key)
    for key,values in d['impulses'].items():
        actual=f.get_editor_property(key)
        for field,val in values.items():assert abs(actual.get_editor_property(field)-val)<.001,(bp,key,field)
    if 'player' in d:
        for key,val in d['player'].items():
            actual=cdo.get_editor_property(key)
            assert (path(actual) if key=='imc_default' else actual)==val,(bp,key)
        assert path(cdo.get_component_by_class(unreal.AscendPlayer3CComponent).get_editor_property('profile'))==d['player3c_profile'],bp
    count+=1
Path(unreal.Paths.project_saved_dir(),'CharacterConfigVerification.json').write_text(json.dumps({'status':'passed','blueprints':count},indent=2))
print('CHARACTER_CONFIG_VERIFIED',count)
