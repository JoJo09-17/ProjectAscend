import unreal,json
from pathlib import Path
root='/Game/ArtAsset/Animations/Archer/Animation/Sequence'
source=unreal.load_asset('/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple')
rows=[]
for folder,kind in [('03_Walk/01_Walk','Walk'),('03_Walk/02_Walk_Combat','Walk_Combat'),('04_Run/01_Run','Run'),('04_Run/02_Run_Combat','Run_Combat')]:
    path=f'{root}/{folder}/01_{kind}_F_0/AS_{kind}_F_0_Loop_Seq'
    seq=unreal.load_asset(path);assert seq
    assert seq.get_editor_property('skeleton')==source.get_editor_property('skeleton')
    rows.append({'source':path,'length':seq.get_play_length(),'authored_speed':unreal.AscendMeleeEditorLibrary.get_authored_movement_speed(seq)})
Path(unreal.Paths.project_saved_dir(),'ArcherMovementInspection.json').write_text(json.dumps(rows,indent=2))
unreal.log(json.dumps(rows))
