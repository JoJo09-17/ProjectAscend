import unreal
lib = unreal.AnimationLibrary
for p in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny', '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
    profile = unreal.load_asset(p)
    montage = profile.light_attacks[0].montage
    print('PROFILE', p, 'MONTAGE', montage.get_path_name())
    print('WEAPON', profile.weapon_attachments[0], profile.blade_base_offset, profile.blade_rotation, profile.blade_length)
    for e in lib.get_animation_notify_events(montage):
        print('EVENT', e.notify_name, lib.get_anim_notify_event_trigger_time(e), lib.get_anim_notify_event_duration(e))
        for n in (e.notify, e.notify_state_class):
            if n:
                print('OBJECT', n.get_path_name(), n.get_class().get_path_name())
                for prop in ('template', 'socket_name', 'location_offset', 'rotation_offset', 'scale', 'attached', 'destroy_at_end', 'mesh', 'static_mesh'):
                    try:
                        print('PROP', prop, n.get_editor_property(prop))
                    except Exception:
                        pass
    for t in lib.get_animation_notify_track_names(montage):
        print('TRACK', t, [str(e.notify_name) for e in lib.get_animation_notify_events_for_track(montage,t)])
