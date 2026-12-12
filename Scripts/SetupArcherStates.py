"""Generate purchased Archer movement states on project Manny without altering attacks."""
import unreal,json
from pathlib import Path

root='/Game/Combat/Ranged/Locomotion'
source_root='/Game/ArtAsset/Animations/Archer/Animation/Sequence'
source_mesh=unreal.load_asset('/Game/ArtAsset/Animations/Archer/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple')
target_mesh=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
retargeter=unreal.load_asset('/Game/Combat/Ranged/Rigs/RTG_Archer_Manny')
profile=unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Archer_Manny')
assert source_mesh and target_mesh and retargeter and profile
directions=[(6,'B_180'),(7,'B_L_45'),(4,'F_L_90'),(2,'F_L_45'),(1,'F_0'),(3,'F_R_45'),(5,'F_R_90'),(8,'B_R_45'),(6,'B_180')]
report={'sequences':[],'rates':[],'status':'pending'}
cache={}

def attack_signature():
    return {'light':[profile.get_ranged_stage(False,i).montage.get_path_name() for i in range(profile.get_ranged_stage_count(False))],
            'heavy_stages':[profile.get_ranged_stage(True,i).montage.get_path_name() for i in range(profile.get_ranged_stage_count(True))],
            'stage_settings':[str(s) for s in list(profile.ranged_light_stages)+list(profile.ranged_heavy_stages)],
            'heavy':profile.get_editor_property('ranged_heavy_montage').get_path_name(),
            'attack_speed':profile.get_editor_property('attack_speed_multiplier'),
            'heavy_pierces':profile.get_editor_property('ranged_heavy_attack').get_editor_property('pierce_enemies'),
            'heavy_release':unreal.AscendMeleeEditorLibrary.get_ranged_timing(profile.get_editor_property('ranged_heavy_montage')).x}

report['attack_signature']=attack_signature()

def retarget(relative):
    path=source_root+'/'+relative
    if path in cache:return cache[path]
    original=unreal.load_asset(path);assert original,path
    assert original.get_editor_property('skeleton')==source_mesh.get_editor_property('skeleton'),path
    destination=root+'/Manny/Archer_'+original.get_name()
    sequence=unreal.load_asset(destination)
    if not sequence:
        results=unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [unreal.EditorAssetLibrary.find_asset_data(path)],source_mesh,target_mesh,retargeter,
            prefix='Archer_',include_referenced_assets=False,overwrite_existing_files=False)
        assert len(results)==1,path
        sequence=results[0].get_asset()
        assert unreal.EditorAssetLibrary.rename_asset(sequence.get_path_name(),destination)
        if '/03_Walk/' in path or '/04_Run/' in path:
            assert unreal.AscendMeleeEditorLibrary.make_locomotion_in_place(sequence)
        sequence.set_editor_property('enable_root_motion',False)
        sequence.set_editor_property('force_root_lock',True)
        sequence.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        assert unreal.AscendMeleeEditorLibrary.sync_foot_ik_tracks(sequence)
        assert unreal.EditorAssetLibrary.save_loaded_asset(sequence,only_if_is_dirty=False)
    cache[path]=sequence
    report['sequences'].append({'source':path,'target':sequence.get_path_name()})
    return sequence

blends={};idles={}
for combat,property_name in [(False,'relaxed_movement'),(True,'combat_movement')]:
    tag='_Combat' if combat else ''
    idle=retarget('01_Idle/'+('02_Idle_Combat/AS_Idle_Combat_Seq' if combat else '01_Idle/AS_Idle_Seq'))
    idles[combat]=idle
    clips=unreal.AscendSaberMovementClips()
    loops={}
    for kind,folder in [('Walk','03_Walk/02_Walk_Combat' if combat else '03_Walk/01_Walk'),
                      ('Run','04_Run/02_Run_Combat' if combat else '04_Run/01_Run')]:
        for phase in ['Loop','Start','Stop']:
            values=[retarget(f'{folder}/{number:02d}_{kind}{tag}_{direction}/AS_{kind}{tag}_{direction}_{phase}_Seq') for number,direction in directions]
            if phase=='Loop':loops[kind]=values
            else:clips.set_editor_property(kind.lower()+'_'+phase.lower(),values)
    jump_folder='05_Jump/02_Jump_Combat/01_Jump_Combat_0' if combat else '05_Jump/01_Jump/01_Jump_0'
    for phase in ['Start','Loop','End']:
        clips.set_editor_property('jump_'+phase.lower(),retarget(f'{jump_folder}/AS_Jump{tag}_{phase}_0_Seq'))
    profile.set_editor_property(property_name,clips)
    name='BS_Archer_CombatWalkRun' if combat else 'BS_Archer_RelaxedWalkRun'
    blend=unreal.load_asset(root+'/'+name)
    if not blend:
        factory=unreal.BlendSpaceFactoryNew()
        factory.set_editor_property('target_skeleton',target_mesh.get_editor_property('skeleton'))
        factory.set_editor_property('preview_skeletal_mesh',target_mesh)
        blend=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,root,unreal.BlendSpace,factory)
        assert unreal.AscendMeleeEditorLibrary.build_saber_blend_space(blend,idle,loops['Walk'],loops['Run'])
        samples=list(blend.get_editor_property('sample_data'))
        for index,(number,direction) in enumerate(directions):
            for offset,kind,folder,speed in [(1,'Walk','03_Walk/02_Walk_Combat' if combat else '03_Walk/01_Walk',200),
                                           (2,'Run','04_Run/02_Run_Combat' if combat else '04_Run/01_Run',600)]:
                original=unreal.load_asset(f'{source_root}/{folder}/{number:02d}_{kind}{tag}_{direction}/AS_{kind}{tag}_{direction}_Loop_Seq')
                authored=unreal.AscendMeleeEditorLibrary.get_authored_movement_speed(original)
                rate=max(.25,min(3.0,speed/authored)) if authored>20 else 1.0
                samples[index*3+offset].set_editor_property('rate_scale',rate)
                report['rates'].append({'combat':combat,'kind':kind,'direction':-180+index*45,'authored_speed':authored,'rate':rate})
        blend.set_editor_property('sample_data',samples)
        assert unreal.EditorAssetLibrary.save_loaded_asset(blend,only_if_is_dirty=False)
    blends[combat]=blend

for field,path in {
    'idle_to_combat':'01_Idle/01_Idle/AS_Idle_to_Idle_Combat_Seq',
    'combat_to_idle':'01_Idle/02_Idle_Combat/AS_Idle_Combat_to_Idle_Seq',
    'walk_to_combat':'03_Walk/04_Walk_to_Walk_Combat/AS_Walk_to_Walk_Combat_Seq',
    'combat_to_walk':'03_Walk/05_Walk_Combat_to_Walk/AS_Walk_Combat_to_Walk_Seq',
    'run_to_combat':'04_Run/03_Run_to_Run_Combat/AS_Run_to_Run_Combat_Seq',
    'combat_to_run':'04_Run/04_Run_Combat_to_Run/AS_Run_Combat_to_Run_Seq',
}.items():profile.set_editor_property(field,retarget(path))
assert attack_signature()==report['attack_signature'],'Attack configuration changed'
# Save movement data before compiling the animation blueprint's dynamic jump players.
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,only_if_is_dirty=False)
bp_path=root+'/ABP_Archer_Manny'
bp=unreal.load_asset(bp_path)
if not bp:
    bp=unreal.EditorAssetLibrary.duplicate_asset('/Game/Characters/Mannequins/Animations/ABP_Manny',bp_path)
    assert unreal.AscendMeleeEditorLibrary.configure_combat_locomotion(bp,blends[True],idles[True],unreal.AscendCombatProfileStyle.ARCHER)
assert unreal.AscendMeleeEditorLibrary.configure_combat_state_variants(bp,blends[False],idles[False],profile)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,only_if_is_dirty=False)
profile.set_editor_property('locomotion_anim_class',unreal.EditorAssetLibrary.load_blueprint_class(bp_path))
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,only_if_is_dirty=False)
assert unreal.EditorAssetLibrary.save_loaded_asset(target_mesh.get_editor_property('skeleton'),only_if_is_dirty=False)
report.update({'status':'complete','blueprint':bp_path,'relaxed_blendspace':blends[False].get_path_name(),'combat_blendspace':blends[True].get_path_name()})
Path(unreal.Paths.project_saved_dir(),'ArcherStatesSetup.json').write_text(json.dumps(report,indent=2))
unreal.log('ARCHER_STATES_CONFIGURED')
