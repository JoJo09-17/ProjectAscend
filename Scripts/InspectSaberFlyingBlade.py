"""Inspect source weapon separation from the hand, retaining the animation's flight trajectory."""
import json
from pathlib import Path
import unreal

rows = []
for index in range(1,5):
    source = unreal.load_asset(f'/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/01_Version_01/04_Combo_Attack_04/AS_Combo_Attack_04_{index:02d}_Seq')
    samples = []
    for frame in range(round(source.get_play_length()*60)+1):
        t = frame/60
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(source,t,unreal.AnimPoseEvaluationOptions())
        hand = unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_r',unreal.AnimPoseSpaces.WORLD)
        blade = unreal.AnimPoseExtensions.get_bone_pose(pose,'Katana_weapon_01',unreal.AnimPoseSpaces.WORLD)
        rel = unreal.MathLibrary.make_relative_transform(blade,hand)
        samples.append({'time':t,'distance':(blade.translation-hand.translation).length(),
                        'translation':list(rel.translation.to_tuple()),'rotation':list(rel.rotation.to_tuple())})
    row = dict(stage=index,length=source.get_play_length(),samples=samples)
    rows.append(row)
    print('FLIGHT',index,'MAX',max(s['distance'] for s in samples),'SAMPLES',[(round(s['time'],2),round(s['distance'],1)) for s in samples[::6]])
Path(unreal.Paths.project_saved_dir(),'SaberFlyingBladeSource.json').write_text(json.dumps(rows,indent=2),encoding='utf-8')
