import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pawn=unreal.GameplayStatics.get_player_pawn(w,0);melee=pawn.get_component_by_class(unreal.AscendMeleeCombatComponent)
accepted=melee.request_attack(False); state=melee.get_combo_hud_state()
open('D:/JoJoEngine/ProjectAscend/Saved/ComboInputCheck.json','w').write(json.dumps({'accepted':accepted,'played':[int(x) for x in state.played_inputs]},indent=2))
