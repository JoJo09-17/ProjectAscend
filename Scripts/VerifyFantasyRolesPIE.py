import unreal,json,traceback
from pathlib import Path
root=Path(unreal.Paths.project_dir());roles=json.loads((root/'Saved/FantasyRoleConfiguration.json').read_text())
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pc=unreal.GameplayStatics.get_player_controller(w,0);original=pc.get_controlled_pawn()
actors=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.AscendPlayerCharacter)
fighter=next(a for a in actors if a.get_class().get_name()=='BP_AscendFighter_C')
state={'index':-1,'rows':[],'pawn':None,'last':None,'done':set(),'elapsed':0.,'montages':[]}
def save(status,error=None):
 (root/'Saved/FantasyRolePIEVerification.json').write_text(json.dumps({'status':status,'roles':state['rows'],'error':error},indent=2))
def cleanup():
 pc.possess(original)
 if fighter: fighter.destroy_actor()
 unreal.unregister_slate_post_tick_callback(state['handle'])
def next_role():
 state['index']+=1
 if state['index']>=len(roles):save('complete');cleanup();return False
 role=roles[state['index']];pawn=original if role['role']=='Saber' else fighter;pc.possess(pawn)
 mesh=pawn.get_component_by_class(unreal.SkeletalMeshComponent);combat=pawn.get_component_by_class(unreal.AscendMeleeCombatComponent)
 assert mesh.get_editor_property('skeletal_mesh_asset').get_path_name()==role['mesh']
 assert combat.get_editor_property('profile').get_path_name()==role['profile']
 assert role['name'] in mesh.get_anim_instance().get_class().get_name()
 row={'role':role['role'],'mesh':role['mesh'],'anim_class':mesh.get_anim_instance().get_class().get_path_name(),'events':[],'montages':[]}
 state.update(pawn=pawn,mesh=mesh,combat=combat,row=row,elapsed=0.,done=set(),last=None);state['rows'].append(row)
 return True
def tick(dt):
 try:
  if state['index']<0:
   next_role();return
  state['elapsed']+=dt;t=state['elapsed'];c=state['combat'];p=state['pawn'];anim=state['mesh'].get_anim_instance();row=state['row']
  montage=anim.get_current_active_montage();name=montage.get_name() if montage else None
  if name!=state['last']:
   row['montages'].append({'time':round(t,3),'name':name});state['last']=name
   if montage:assert roles[state['index']]['name'] in name or name.startswith(('DynamicMontage','AnimMontage_'))
  events=[(.5,'attack'),(.54,'early'),(.58,'rapid'),(.85,'window'),(1.05,'window2'),(1.3,'window3'),(4.5,'stopped'),(5.,'attack2'),(5.25,'dodge_cancel'),(6.2,'cancel_check'),(7.,'skill'),(7.25,'skill_cancel'),(8.,'skill_check')]
  for when,event in events:
   if t<when or event in state['done']:continue
   state['done'].add(event);r={'event':event,'time':round(t,3)}
   if event in ['attack','early','rapid','window','window2','window3','attack2']:r['accepted']=c.request_attack(False)
   elif event=='stopped':r['attacking']=c.is_attacking();assert not r['attacking'];assert not c.is_damage_window_open()
   elif event=='dodge_cancel':c.cancel_attack();r['dodge_animation']=p.play_dodge_animation(unreal.Vector(1,0,0))
   elif event in ['cancel_check','skill_check']:assert not c.is_attacking();assert not c.is_damage_window_open();assert not c.is_primary_melee_skill_active();r['cleared']=True
   elif event=='skill':r['accepted']=c.request_primary_melee_skill()
   elif event=='skill_cancel':c.cancel_attack()
   row['events'].append(r)
  if t>9:
   row['distinct_attack_montages']=len(set(x['name'] for x in row['montages'] if x['name'] and x['time']<4.5))
   assert row['distinct_attack_montages']>=2,('No buffered combo transition',row)
   row['root_motion_mode']=str(anim.get_editor_property('root_motion_mode'))
   if state['index']==1:
    c.request_attack(False);p.die();row['death_clears_attack']=not c.is_attacking() and not c.is_damage_window_open();assert row['death_clears_attack']
   next_role()
 except Exception:
  save('failed',traceback.format_exc());cleanup()
state['handle']=unreal.register_slate_post_tick_callback(tick)
unreal._fantasy_pie_test=state
print('FANTASY_PIE_TEST_RUNNING')



