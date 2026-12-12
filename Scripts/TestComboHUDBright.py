import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pc=unreal.GameplayStatics.get_player_controller(w,0);pawn=unreal.GameplayStatics.get_player_pawn(w,0);melee=pawn.get_component_by_class(unreal.AscendMeleeCombatComponent)
accepted=melee.request_attack(False); state=melee.get_combo_hud_state()
h=unreal.WidgetLibrary.get_all_widgets_of_class(w,unreal.AscendCombatHUDWidget,False)[0]; h.refresh_from_gameplay()
open('D:/JoJoEngine/ProjectAscend/Saved/ComboInputCheck.json','w').write(json.dumps({'accepted':accepted,'played':[int(x) for x in state.played_inputs]},indent=2))
unreal.SystemLibrary.execute_console_command(w,'Shot showui filename=ComboHUD_LightPressed.png -nosuffix',pc)
