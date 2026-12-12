"""Retarget weapon motion in root space, then encode it in each target hand frame.

Never share hand-local flight transforms between skeletons with different hand axes.
Preserves damage, timing and feedback tuning on existing assets.
"""
import json, math
from pathlib import Path
import unreal

saved=Path(unreal.Paths.project_saved_dir())
rows=json.loads((saved/'SaberLightFourthHeavyPrepared.json').read_text())
compose=unreal.MathLibrary.compose_transforms
relative=unreal.MathLibrary.make_relative_transform
inverse=unreal.MathLibrary.invert_transform
report=[]

def bones(seq,t,names):
    pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(seq,t,unreal.AnimPoseEvaluationOptions())
    root=unreal.AnimPoseExtensions.get_bone_pose(pose,'root',unreal.AnimPoseSpaces.WORLD)
    return [relative(unreal.AnimPoseExtensions.get_bone_pose(pose,n,unreal.AnimPoseSpaces.WORLD),root) for n in names]

for row in rows:
    if row['stage']>3:continue
    profile=unreal.load_asset(row['profile']); stages=list(profile.light_fourth_heavy_follow_ups)
    stage=stages[row['stage']-1]; previous=stage.flying_blade
    target=unreal.load_asset(row['sequence']); source=unreal.load_asset(row['source'])
    attachment=profile.weapon_attachments[0]
    release,catch=previous.release_time,previous.catch_time
    def held(t):return compose(attachment.offset,bones(target,t,[str(attachment.bone)])[0])
    source_release=bones(source,release,['Katana_weapon_01'])[0]
    source_catch=bones(source,catch,['Katana_weapon_01'])[0]
    held_release,held_catch=held(release),held(catch)
    shift0=held_release.translation-source_release.translation
    shift1=held_catch.translation-source_catch.translation
    # Mesh-to-weapon rotation is constant. Positional grip correction belongs in
    # root space so it cannot orbit around the weapon as the blade spins.
    mesh_alignment=relative(held_catch,source_catch)
    mesh_alignment.translation=unreal.Vector()
    mesh_alignment.scale3d=unreal.Vector(1,1,1)
    samples=[]; errors=[]; old_errors=[]; angle_errors=[]
    for frame in range(round(target.get_play_length()*120)+1):
        t=frame/120
        hand=bones(target,t,[str(attachment.bone)])[0]
        blade=bones(source,t,['Katana_weapon_01'])[0]
        alpha=max(0.,min(1.,(t-release)/(catch-release)))
        desired=compose(mesh_alignment,blade)
        desired.translation=blade.translation+shift0*(1-alpha)+shift1*alpha
        desired.scale3d=unreal.Vector(1,1,1)
        # Runtime: Attachment * Sample * TargetHand = DesiredRootSpaceWeapon.
        delta=compose(inverse(attachment.offset),relative(desired,hand))
        samples.append(delta)
        reconstructed=compose(compose(attachment.offset,delta),hand)
        if release+.04<t<catch-.04:
            errors.append((reconstructed.translation-desired.translation).length())
            dot=abs(sum(getattr(reconstructed.rotation,k)*getattr(desired.rotation,k) for k in 'xyzw'))
            angle_errors.append(math.degrees(2*math.acos(min(1.,dot))))
            old=compose(compose(attachment.offset,previous.grip_relative_samples[frame]),hand)
            old_errors.append((old.translation-desired.translation).length())
    assert max(errors)<.01 and max(angle_errors)<.01,(row['role'],max(errors),max(angle_errors))
    path=f"/Game/Combat/Saber/FlyingBlade/DA_Saber_FlyingBlade_04_{row['stage']:02d}"
    if row['role']!='Manny':path+='_'+row['role']
    flight=unreal.load_asset(path)
    if not flight:
        assert unreal.EditorAssetLibrary.duplicate_asset(previous.get_path_name().split('.')[0],path)
        flight=unreal.load_asset(path)
    flight.set_editor_property('sample_rate',120.)
    flight.set_editor_property('grip_relative_samples',samples)
    assert unreal.EditorAssetLibrary.save_loaded_asset(flight,False)
    stage.set_editor_property('flying_blade',flight); stages[row['stage']-1]=stage
    profile.set_editor_property('light_fourth_heavy_follow_ups',stages)
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile,False)
    report.append(dict(role=row['role'],stage=row['stage'],asset=path,
        old_max_position_error_cm=max(old_errors),max_position_error_cm=max(errors),max_rotation_error_deg=max(angle_errors)))
(saved/'SaberFlyingBladeFrames.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('SABER_FLIGHT_FRAMES_REBAKED',report)
