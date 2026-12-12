"""Validate generated assets and sample root/body/attack trajectories without altering sources."""
import json
from pathlib import Path
import unreal

source = '/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon'
root = '/Game/Combat/ElementalDragon'
report = {'locomotion': {}, 'attacks': {}}
profile = unreal.load_asset(root+'/Elements/DA_Dragon_Fire') or unreal.load_asset(root+'/DA_ElementalDragon')
assert profile and len(profile.attacks) == 7
assert profile.get_editor_property('hit_reaction_material') == unreal.load_asset('/Game/Materials/DA_HitReact_Enemy')
for field in ['take_off_montage','land_montage','air_hit_montage','air_fall_montage','air_death_montage']:
    assert profile.get_editor_property(field),field
bp = unreal.load_asset('/Game/Blueprints/AI/BP_ElementalDragon')
assert bp
dragon = unreal.get_default_object(bp.generated_class())
assert dragon.dragon_profile == profile
assert dragon.get_component_by_class(unreal.AscendMeleeCombatComponent).profile == profile
assert dragon.get_editor_property('ability_set')
rotation = dragon.get_component_by_class(unreal.SkeletalMeshComponent).get_editor_property('relative_rotation')
assert abs(rotation.pitch)<.01 and abs(rotation.roll)<.01 and abs(rotation.yaw+90)<.01, str(rotation)
assert dragon.get_component_by_class(unreal.WidgetComponent).get_editor_property('widget_class')
opts = unreal.AnimPoseEvaluationOptions()
opts.set_editor_property('evaluation_type', unreal.AnimDataEvalType.RAW)

def position(pose, bone):
    t = unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.WORLD)
    p = t.translation
    return [round(p.x,3),round(p.y,3),round(p.z,3)]

for name in ['El_IP_Walk_Forward','El_IP_Trot_Forward','El_IP_Run_Forward','El_IP_WalkBack']:
    seq = unreal.load_asset(source+'/Animations/In_Place/'+name)
    samples = []
    for fraction in [0,.125,.25,.375,.5,.625,.75,.875,1]:
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq, seq.get_play_length()*fraction, opts)
        samples.append({b: position(pose,b) for b in ['root','cg','pelvis','head','l-foot','r-foot']})
    for bone in ['root','cg','pelvis']:
        assert max(abs(samples[-1][bone][i]-samples[0][bone][i]) for i in range(3)) < .2, name+' loop discontinuity '+bone
        assert max(abs(s[bone][i]-samples[0][bone][i]) for s in samples for i in range(2)) < 25, name+' authored horizontal travel '+bone
    report['locomotion'][name] = samples

for a in profile.attacks:
    assert a.montage and a.damage > 0
    assert unreal.AscendMeleeEditorLibrary.get_montage_slot(a.montage) == ('DragonAirSlot' if a.get_editor_property('air_only') else 'DragonSlot')
    seq_name = {'Bite':'Common/El_C_Attack_Bite_Front','ClawLeft':'Common/El_C_Attack_Paw_Left','ClawRight':'Common/El_C_Attack_Paw_Right','TailLeft':'In_Place/El_IP_Attack_Tail_Left','TailRight':'In_Place/El_IP_Attack_Tail_Right','FireBall':'Common/El_C_Attack_FireBall','AirFireBall':'Common/El_C_Attack_FireBall'}[str(a.name)]
    seq = unreal.load_asset(source+'/Animations/'+seq_name)
    poses = []
    for i in range(13):
        t = seq.get_play_length()*i/12
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,opts)
        poses.append({'time': round(t,3), 'bone': position(pose,a.hit_bone), 'jaw': position(pose,'jaw'), 'pelvis':position(pose,'pelvis')})
    report['attacks'][str(a.name)] = poses
report['flight']={}
for name in ['El_C_Fly_Backwards','El_C_Fly_Stand','El_C_Fly_Forward']:
    seq=unreal.load_asset(source+'/Animations/Common/'+name)
    samples=[{b:position(unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,seq.get_play_length()*f,opts),b) for b in ['root','cg','pelvis']} for f in [0,.125,.25,.375,.5,.625,.75,.875,1]]
    for b in ['root','cg','pelvis']:
        assert max(abs(samples[-1][b][i]-samples[0][b][i]) for i in range(3))<.2,name+' loop '+b
        assert max(abs(s[b][i]-samples[0][b][i]) for s in samples for i in [0,1])<25,name+' horizontal drift '+b
    report['flight'][name]=samples
report['status'] = 'passed'
Path(unreal.Paths.project_saved_dir(), 'ElementalDragonAssets.json').write_text(json.dumps(report,indent=2), encoding='utf-8')
unreal.log('ELEMENTAL_DRAGON_ASSETS_VERIFIED')
