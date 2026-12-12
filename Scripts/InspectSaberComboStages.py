import unreal
lib=unreal.AnimationLibrary
for profile_path in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny','/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
 p=unreal.load_asset(profile_path)
 print('PROFILE',profile_path,'MIXED',p.get_editor_property('bAllowMixedCombos'),'RESET',p.melee_combo_reset_delay)
 for label,stages in (('LIGHT',p.light_attacks),('HEAVY',p.heavy_attacks)):
  for i,stage in enumerate(stages,1):
   m=stage.montage
   print(label,i,m.get_path_name(),'LENGTH',m.get_play_length(),'TRANSITION',stage.combo_transition_time)
   for e in lib.get_animation_notify_events(m):
    print(' EVENT',e.notify_name,round(lib.get_anim_notify_event_trigger_time(e),3),round(lib.get_anim_notify_event_duration(e),3),e.notify_state_class.get_class().get_name() if e.notify_state_class else '')
   deps=unreal.AssetRegistryHelpers.get_asset_registry().get_dependencies(m.get_outer().get_path_name(),unreal.AssetRegistryDependencyOptions(include_hard_package_references=True))
   print(' SEQUENCES',[str(d) for d in deps if isinstance(unreal.load_asset(str(d)),unreal.AnimSequence)])
