import unreal
profile = unreal.load_asset('/Game/Combat/Melee/Profiles/DA_Saber_Manny')
print('WEAPON', profile.weapon_bone, profile.weapon_offset, profile.blade_base_offset, profile.blade_rotation, profile.blade_length)
for a in profile.weapon_attachments:
    print('ATTACHMENT', a.bone, a.offset)
for name in ('NS_Katana_LightAttack_001', 'NS_Katana_Trail'):
    obj = unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/' + name)
    assert isinstance(obj, unreal.NiagaraSystem)
    print('SYSTEM', obj.get_path_name(), list(unreal.AscendMeleeEditorLibrary.get_niagara_user_parameter_names(obj)))
for chain in ('light_attacks', 'heavy_attacks'):
    for attack in profile.get_editor_property(chain):
        montage = attack.montage
        print('ATTACK', chain, montage.get_path_name())
        for event in unreal.AnimationLibrary.get_animation_notify_events(montage):
            print('NOTIFY', event.notify_state_class, unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event), unreal.AnimationLibrary.get_anim_notify_event_duration(event))
print('TIMED_CLASS', hasattr(unreal, 'AnimNotifyState_TimedNiagaraEffect'))
