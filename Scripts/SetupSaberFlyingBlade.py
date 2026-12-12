"""Bake the source weapon bone into editable flight DAs and bind Combo04 stages."""
import json
from pathlib import Path
import unreal

lib=unreal.AscendMeleeEditorLibrary
assets=unreal.EditorAssetLibrary
folder='/Game/Combat/Saber/FlyingBlade'
windows=((.066667,1.12),(.233333,1.32),(.316667,1.34))
profiles=[unreal.load_asset(p) for p in (
    '/Game/Combat/Melee/Profiles/DA_Saber_Manny',
    '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')]
report=[]
for index,(release,catch) in enumerate(windows,1):
    source=unreal.load_asset(f'/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/01_Version_01/04_Combo_Attack_04/AS_Combo_Attack_04_{index:02d}_Seq')
    def relative_at(t):
        pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(source,t,unreal.AnimPoseEvaluationOptions())
        hand=unreal.AnimPoseExtensions.get_bone_pose(pose,'hand_r',unreal.AnimPoseSpaces.WORLD)
        blade=unreal.AnimPoseExtensions.get_bone_pose(pose,'Katana_weapon_01',unreal.AnimPoseSpaces.WORLD)
        return unreal.MathLibrary.make_relative_transform(blade,hand)
    grip_inverse=unreal.MathLibrary.invert_transform(relative_at(catch))
    samples=[unreal.MathLibrary.compose_transforms(grip_inverse,relative_at(frame/120))
             for frame in range(round(source.get_play_length()*120)+1)]
    name=f'DA_Saber_FlyingBlade_04_{index:02d}'
    flight=unreal.load_asset(f'{folder}/{name}')
    if not flight:
        factory=unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class',unreal.AscendFlyingBladeProfile)
        flight=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,unreal.AscendFlyingBladeProfile,factory)
    assert flight
    flight.set_editor_property('release_time',release)
    flight.set_editor_property('catch_time',catch)
    flight.set_editor_property('sample_rate',120.)
    flight.set_editor_property('grip_relative_samples',samples)
    flight.set_editor_property('grip_blend_time',.04)
    flight.set_editor_property('damage_interval',.1)
    flight.set_editor_property('tick_damage_scale',.2)
    flight.set_editor_property('hit_half_width',16.)
    feedback=unreal.AscendFeedbackImpulse()
    for key,value in {'shake_location_amplitude':1.8,'shake_rotation_amplitude':.45,
                      'shake_frequency':28.,'rumble_intensity':.45,'rumble_left_large':True,
                      'rumble_right_large':True,'rumble_left_small':True,'rumble_right_small':True}.items():
        feedback.set_editor_property(key,value)
    flight.set_editor_property('contact_feedback',feedback)
    assert assets.save_loaded_asset(flight,False)
    for profile in profiles:
        profile.set_editor_property('prioritize_light_fourth_heavy_follow_up',True)
        profile.set_editor_property('light_fourth_heavy_input_grace',1.2)
        stages=list(profile.light_fourth_heavy_follow_ups)
        assert len(stages)==4
        stage=stages[index-1]
        stage.set_editor_property('flying_blade',flight)
        stage.set_editor_property('combo_transition_time',catch)
        stages[index-1]=stage
        montage=stage.montage
        assert lib.set_melee_window(montage,release,catch-release)
        # Keep response wind active for the entire thrown blade, until the catch.
        anim=unreal.AnimationLibrary
        track='Branch Wind'
        anim.remove_animation_notify_events_by_track(montage,track)
        anim.add_animation_notify_state_event(montage,track,release,catch-release,unreal.AscendWindOutputNotifyState)
        assert assets.save_loaded_asset(montage,False)
        profile.set_editor_property('light_fourth_heavy_follow_ups',stages)
        assert assets.save_loaded_asset(profile,False)
    report.append({'stage':index,'asset':flight.get_path_name(),'release':release,'catch':catch,'samples':len(samples),
                   'max_offset_cm':max(s.translation.length() for s in samples)})
Path(unreal.Paths.project_saved_dir(),'SaberFlyingBladeSetup.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('SABER_FLYING_BLADE_CONFIGURED',report)
# The initial source samples are only an intermediate bake. Each target skeleton
# needs its own hand coordinate conversion before these assets can be played.
import runpy
runpy.run_path(str(Path(unreal.Paths.project_dir(),'Scripts/RebakeSaberFlyingBladeFrames.py')))
