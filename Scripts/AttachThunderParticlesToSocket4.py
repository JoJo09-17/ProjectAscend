"""Attach every Thunder 019 companion particle cue to the equipped weapon Socket_4."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
profile=unreal.load_asset('/Game/Combat/FX/Saber/Light/DA_SaberFX_Thunder')
particles=unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_ThunderParticles019')
samplers=unreal.AscendEnergyEditorLibrary.use_component_origin_for_mesh_location(particles)
assert samplers>0
assert unreal.EditorAssetLibrary.save_loaded_asset(particles,False)
entries=dict(profile.cues);windows=bursts=0
profile.modify()
for key,cue in entries.items():
    trails=[];seen=False
    for notify in cue.weapon_trails:
        if notify.get_editor_property('niagara_system')==particles:
            if seen:continue
            seen=True;notify.modify()
            notify.set_editor_property('socket_name','Socket_4')
            notify.set_editor_property('location_offset',unreal.Vector())
            notify.set_editor_property('rotation_offset',unreal.Rotator())
            windows+=1
        trails.append(notify)
    cue.set_editor_property('weapon_trails',trails)
    for notify in cue.bursts:
        if notify.get_editor_property('template')==particles:
            notify.modify()
            notify.set_editor_property('attachment_target',unreal.AscendNinjaAttachmentTarget.PRIMARY_WEAPON)
            notify.set_editor_property('weapon_socket_name','Socket_4')
            notify.set_editor_property('attached',True)
            notify.set_editor_property('location_offset',unreal.Vector())
            notify.set_editor_property('rotation_offset',unreal.Rotator())
            notify.set_editor_property('bind_ninja_canvas',False)
            bursts+=1
    entries[key]=cue
profile.set_editor_property('cues',entries)
assert unreal.EditorAssetLibrary.save_loaded_asset(profile,False)
for cue in profile.cues.values():
    matching=[n for n in cue.weapon_trails if n.get_editor_property('niagara_system')==particles]
    assert len(matching)<=1
    assert all(str(n.get_editor_property('socket_name'))=='Socket_4' for n in matching)
print('THUNDER_PARTICLES_SOCKET4',windows,bursts,'DISABLED_HAND_SAMPLERS',samplers)
