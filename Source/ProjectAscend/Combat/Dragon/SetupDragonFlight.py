"""Add flight and the shared hit material to the existing dragon without resetting ground tuning."""
import unreal
ROOT='/Game/Combat/ElementalDragon'
SOURCE='/Game/ArtAsset/Character/Monster/T3/Elemental_Dragon/Animations'
lib=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
profile=unreal.load_asset(ROOT+'/DA_ElementalDragon')
assert profile
profile.set_editor_property('hit_reaction_material',unreal.load_asset('/Game/Materials/DA_HitReact_Enemy'))

def save(a): assert lib.save_loaded_asset(a,only_if_is_dirty=False)

def montage(label,source,slot='DragonSlot'):
    seq=unreal.load_asset(SOURCE+'/'+source)
    # Keep source animations untouched. Lock the flight reaction root on our own copy.
    if label=='AirHit':
        path=ROOT+'/Animations/A_Dragon_AirHit'
        seq=unreal.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(seq.get_path_name(),path)
        seq.set_editor_property('enable_root_motion',False)
        seq.set_editor_property('force_root_lock',True)
        seq.set_editor_property('root_motion_root_lock',unreal.RootMotionRootLock.ZERO)
        save(seq)
    path=ROOT+'/Montages/AM_Dragon_'+label
    if lib.does_asset_exist(path): a=unreal.load_asset(path)
    else:
        f=unreal.AnimMontageFactory()
        f.set_editor_property('source_animation',seq)
        f.set_editor_property('target_skeleton',seq.get_editor_property('skeleton'))
        a=tools.create_asset('AM_Dragon_'+label,ROOT+'/Montages',unreal.AnimMontage,f)
    assert unreal.AscendMeleeEditorLibrary.set_montage_slot(a,slot)
    for name,t in [('blend_in',.2),('blend_out',.24)]:
        b=a.get_editor_property(name); b.set_editor_property('blend_time',t); a.set_editor_property(name,b)
    save(a)
    return a

for field,label,source in [
    ('take_off_montage','TakeOff','In_Place/El_IP_Take_Off'),
    ('land_montage','Land','In_Place/El_IP_Land'),
    ('air_hit_montage','AirHit','Common/El_C_Fly_Hit_Recover'),
    ('air_fall_montage','AirFall','Common/El_C_Fly_Fall_Loop'),
    ('air_death_montage','AirDeath','Common/El_C_Fly_Fall_Death')]:
    a=montage(label,source)
    if label=='AirDeath': a.set_editor_property('enable_auto_blend_out',False); save(a)
    profile.set_editor_property(field,a)

air=montage('AirFireBall','Common/El_C_Attack_FireBall','DragonAirSlot')
assert unreal.AscendDragonEditorLibrary.set_attack_timing(air,1.06,1.2,True)
save(air)
attacks=[a for a in profile.get_editor_property('attacks') if str(a.get_editor_property('name'))!='AirFireBall']
attack=unreal.AscendDragonAttack()
for k,v in dict(name='AirFireBall',montage=air,projectile=True,air_only=True,damage=16.,min_range=250.,max_range=1800.,min_angle=-28.,max_angle=28.,cooldown=3.5,recovery=.7,aim_lock_fraction=.22,hit_bone='jaw').items(): attack.set_editor_property(k,v)
attacks.append(attack)
profile.set_editor_property('attacks',attacks)
save(profile)

abp=unreal.load_asset(ROOT+'/ABP_ElementalDragon')
ground=unreal.load_asset(ROOT+'/BS_Dragon_Ground')
ground_sequences=[unreal.load_asset(SOURCE+'/'+s) for s in ['In_Place/El_IP_WalkBack','Common/El_C_Idle_Combat','In_Place/El_IP_Walk_Forward','In_Place/El_IP_Trot_Forward','In_Place/El_IP_Run_Forward']]
assert unreal.AscendDragonEditorLibrary.build_animation(abp,ground,ground_sequences,[-120.,0.,150.,300.,520.])
path=ROOT+'/BS_Dragon_Flight'
if lib.does_asset_exist(path): blend=unreal.load_asset(path)
else:
    f=unreal.BlendSpaceFactory1D(); f.set_editor_property('target_skeleton',ground.get_editor_property('skeleton'))
    blend=tools.create_asset('BS_Dragon_Flight',ROOT,unreal.BlendSpace1D,f)
sequences=[unreal.load_asset(SOURCE+'/Common/'+s) for s in ['El_C_Fly_Backwards','El_C_Fly_Stand','El_C_Fly_Forward']]
assert unreal.AscendDragonEditorLibrary.add_flight_animation(abp,blend,sequences),'Flight anim graph failed'
for asset in [ground,blend,abp,ground.get_editor_property('skeleton')]: save(asset)
unreal.log('DRAGON_FLIGHT_SETUP_COMPLETE')
