import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pc=unreal.GameplayStatics.get_player_controller(w,0);h=unreal.WidgetLibrary.get_all_widgets_of_class(w,unreal.AscendCombatHUDWidget,False)[0]
h.refresh_from_gameplay(); s=h.get_combo_hud_state() if hasattr(h,'get_combo_hud_state') else None
open('D:/JoJoEngine/ProjectAscend/Saved/ComboHUDLiveState.json','w').write(json.dumps({'state':str(s)},indent=2))
unreal.SystemLibrary.execute_console_command(w,'Shot showui filename=ComboHUD_LightPressed.png -nosuffix',pc)
