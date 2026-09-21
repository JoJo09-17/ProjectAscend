import unreal,json
from pathlib import Path
blend=unreal.load_asset('/Game/Combat/Melee/Locomotion/BS_Saber_WalkRun')
samples=list(blend.get_editor_property('sample_data'))
directions=[(6,'B_180'),(7,'B_L_45'),(4,'F_L_90'),(2,'F_L_45'),(1,'F_0'),(3,'F_R_45'),(5,'F_R_90'),(8,'B_R_45'),(6,'B_180')]
root='/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2'
report=[]
for index,(number,direction) in enumerate(directions):
    for offset,folder,kind,speed in [(1,'03_Walk/05_Walk_Combat_RM','Walk',200),(2,'04_Run/04_Run_Combat_RM','Run',600)]:
        path=f'{root}/{folder}/{number:02d}_{kind}_Combat_{direction}_RM/{kind}_Combat_Loop_{direction}_RM_Seq'
        source=unreal.load_asset(path)
        assert source,path
        authored=unreal.AscendMeleeEditorLibrary.get_authored_movement_speed(source)
        rate=max(.25,min(3.0,speed/authored)) if authored>20 else 1.0
        samples[index*3+offset].set_editor_property('rate_scale',rate)
        report.append({'direction':-180+index*45,'kind':kind,'speed':speed,'authored_speed':authored,'rate':rate})
blend.set_editor_property('sample_data',samples)
assert unreal.EditorAssetLibrary.save_loaded_asset(blend)
Path(unreal.Paths.project_saved_dir(),'SaberLocomotionRates.json').write_text(json.dumps(report,indent=2))
unreal.log('SABER_LOCOMOTION_RATES_CALIBRATED')
