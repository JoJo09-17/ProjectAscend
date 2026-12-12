import unreal, json
from pathlib import Path
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert w and 'DevelopmentMap' in w.get_name(), 'Use DevelopmentMap PIE'
p=unreal.GameplayStatics.get_player_pawn(w,0)
c=p.get_component_by_class(unreal.AscendMeleeCombatComponent)
h=unreal.WidgetLibrary.get_all_widgets_of_class(w,unreal.AscendCombatHUDWidget,False)[0]
report={'map':w.get_name(),'samples':[],'checks':{}}
start=unreal.GameplayStatics.get_time_seconds(w)
stage=0
handle=None
def snapshot(label):
    state=c.get_combo_hud_state()
    entry={'label':label,'time':unreal.GameplayStatics.get_time_seconds(w)-start,'opacity':h.get_combo_opacity(),'routes':[{'keys':''.join('Y' if k else 'X' for k in r.inputs),'accepted':r.accepted_count} for r in state.routes]}
    report['samples'].append(entry)
    return entry
def tick(dt):
    global stage,handle
    try:
        t=unreal.GameplayStatics.get_time_seconds(w)-start
        if stage==0:
            e=snapshot('initial_idle');report['checks']['initial_hidden']=e['opacity']==0
            report['checks']['first_input']=c.request_attack(False);stage=1
        elif stage==1 and t>.08:
            e=snapshot('first_accepted');report['checks']['full_future_route']=any(len(r['keys'])>r['accepted'] and r['accepted']==1 for r in e['routes'])
            report['checks']['visible']=e['opacity']>.9
            report['checks']['buffer_input']=c.request_attack(False);stage=2
        elif stage==2 and t>.16:
            e=snapshot('buffer_accepted');report['checks']['buffer_lit']=all(r['accepted']==2 for r in e['routes']) and bool(e['routes'])
            unreal.SystemLibrary.execute_console_command(w,'Shot showui filename=ComboHints_ButtonsOnly.png -nosuffix');stage=3
        elif stage==3 and t>1.8:
            c.cancel_attack();snapshot('cancelled');stage=4
        elif stage==4 and t>8.0:
            e=snapshot('idle_after_move');report['checks']['hidden_after_idle']=e['opacity']==0
            c.request_attack(True);stage=5
        elif stage==5 and t>8.15:
            e=snapshot('reactivated');report['checks']['reactivated']=e['opacity']>.9
            c.cancel_attack();stage=6
            Path('D:/JoJoEngine/ProjectAscend/Saved/ComboHintsPIE.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
            unreal.unregister_slate_post_tick_callback(handle)
        if stage==4 and t<4:
            p.add_movement_input(unreal.Vector(0,1,0),.35,False)
    except Exception as ex:
        report['error']=str(ex)
        Path('D:/JoJoEngine/ProjectAscend/Saved/ComboHintsPIE.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
        unreal.unregister_slate_post_tick_callback(handle)
handle=unreal.register_slate_post_tick_callback(tick)
