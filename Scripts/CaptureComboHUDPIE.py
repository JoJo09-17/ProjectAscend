import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pc=unreal.GameplayStatics.get_player_controller(w,0);pawn=unreal.GameplayStatics.get_player_pawn(w,0)
huds=unreal.WidgetLibrary.get_all_widgets_of_class(w,unreal.AscendCombatHUDWidget,False)
melee=pawn.get_component_by_class(unreal.AscendMeleeCombatComponent) if pawn else None
s=melee.get_combo_hud_state() if melee else None
out={'pawn':str(pawn),'pawn_class':pawn.get_class().get_name() if pawn else None,'components':[c.get_class().get_name() for c in pawn.get_components_by_class(unreal.ActorComponent)] if pawn else [],'hud_count':len(huds),'hud_classes':[x.get_class().get_name() for x in huds],'light_length':s.light_chain_length if s else None,'heavy_length':s.heavy_chain_length if s else None,'mixed':s.mixed_inputs if s else None,'played':list(s.played_inputs) if s else None}
open('D:/JoJoEngine/ProjectAscend/Saved/ComboHUDPIE.json','w').write(json.dumps(out,indent=2))
unreal.SystemLibrary.execute_console_command(w,'Shot showui filename=ComboHUD_PIE.png -nosuffix',pc)
