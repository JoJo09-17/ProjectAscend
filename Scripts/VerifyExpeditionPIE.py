"""Exercise expedition station actions across actual PIE travel, preserving the player's save."""
import json
import time
import traceback
from pathlib import Path
import unreal as u

class Check:
    def __init__(self):
        self.level=u.get_editor_subsystem(u.LevelEditorSubsystem)
        self.ed=u.get_editor_subsystem(u.UnrealEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        assert self.level.load_level('/Game/Expedition/Maps/L_SkyHarbor')
        saved=Path(u.Paths.project_saved_dir()).resolve()
        self.report=saved/'ExpeditionFirstRunPIE.json'
        self.slot=saved/'SaveGames/Ascend_Expedition_v1.sav'
        self.backup=self.slot.with_suffix('.expedition-test-backup')
        assert not self.backup.exists(),'Previous test backup needs restoring'
        if self.slot.exists():self.slot.rename(self.backup)
        self.results=[];self.idx=0;self.next=0;self.start=time.monotonic();self.finished=False
        self.steps=[
            ('Guild','接受失联小队委托'),('Shop','购买月露药水'),('Bank','全部存入'),('Lift','乘梯下潜'),
            ('Berry','采野果'),('Fight','@combat'),('Fight','收集凝露'),('Camp','投料野果'),('Camp','投料凝露'),('Camp','做好就吃'),
            ('Squad','调查日志'),('Squad','带上队徽'),('Gate','打开近路'),('Gate','通过近路'),('Exit','撤回主城'),
            ('Guild','报告小队位置'),('Guild','交还队徽'),('Bank','全部存入'),('Lift','乘梯下潜'),('ReturnGate','通过近路'),('Survey','记录深谷路标'),
            ('Cache','搜索遗迹钱袋'),('Gate','@death'),('Gate','打捞第1格'),('Guild','提交深谷勘察')]
        self.write('running')
        self.handle=u.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()
    def write(self,status,error=''):
        self.report.write_text(json.dumps(dict(status=status,checks=self.results,landing=getattr(self,"landing_check",None),error=error),indent=2,ensure_ascii=False),encoding='utf8')
    def finish(self,status,error=''):
        self.write(status,error)
        self.finished=True
        self.level.editor_request_end_play()
    def tick(self,dt):
        try:
            if self.finished:
                if self.level.is_in_play_in_editor():return
                if self.slot.exists():self.slot.unlink()
                if self.backup.exists():self.backup.rename(self.slot)
                u.unregister_slate_post_tick_callback(self.handle);return
            now=time.monotonic()
            if now-self.start>240:raise RuntimeError('timeout at '+str(self.idx))
            if now<self.next:return
            self.next=now+.18
            w=self.ed.get_game_world()
            if not w:return
            dirs=u.GameplayStatics.get_all_actors_of_class(w,u.AscendExpedition)
            if not dirs:return
            d=dirs[0];p=u.GameplayStatics.get_player_pawn(w,0)
            if not p:return
            assert 'Archer' in p.get_class().get_name(),p.get_class().get_name()
            key,action=self.steps[self.idx]
            points=[a for a in u.GameplayStatics.get_all_actors_of_class(w,u.TargetPoint) if a.actor_has_tag(key)]
            secs=u.GameplayStatics.get_time_seconds(w)
            if self.idx==0 and secs<2:return
            if self.idx==0 and secs>=2:
                crystals=sorted(u.GameplayStatics.get_all_actors_of_class(w,u.AscendElementCrystal),key=lambda c:c.get_name())
                assert len(crystals)==len({c.get_editor_property('element') for c in crystals})==5
                step=getattr(self,'crystal_step',0)
                if step<15:
                    c=crystals[step//3]
                    if step%3==0:
                        p.set_actor_location(c.get_actor_location()+u.Vector(0,90,100),False,True)
                    elif step%3==1:
                        assert c.is_in_interaction_range(p)
                        assert u.AscendElementCrystal.inject_interaction_input(w,True)
                    else:
                        assert u.AscendElementCrystal.inject_interaction_input(w,False)
                        component=p.get_component_by_class(u.AscendElementComponent)
                        if component.get_element()!=c.get_editor_property('element'):
                            attempts=getattr(self,'crystal_retries',0)
                            assert attempts<4,(step,c.get_name(),str(c.get_interaction_prompt()),str(component.get_element()),p.get_actor_location().to_tuple())
                            self.crystal_retries=attempts+1
                            self.crystal_step=step-1
                            self.next=now+.55
                            return
                        self.crystal_retries=0
                    self.crystal_step=step+1
                    self.next=now+.45
                    return
            if not hasattr(self,'shots'):self.shots=set()
            shot=None
            if self.idx==0:shot='Harbor'
            elif self.idx==4 and not d.get_editor_property('dungeon'):
                z=p.get_actor_location().z
                if 9100<z<9900:shot='LiftCloud'
                elif 3400<z<4700:shot='LiftValley'
                elif 220<z<650:shot='Docked'
                if z<120:self.docked=p.get_actor_location()
            elif self.idx==4 and d.get_editor_property('dungeon'):shot='Trail'
            if shot and shot not in self.shots:
                self.shots.add(shot)
                dest=self.report.parent/'Screenshots'/('Expedition_'+shot+'.png')
                u.SystemLibrary.execute_console_command(w,'Shot filename="'+str(dest)+'" -nosuffix')
                self.next=now+.45
                return
            if not points:return
            if self.idx==4 and d.get_editor_property('dungeon') and not hasattr(self,'door_start'):
                assert {'LiftCloud','LiftValley','Docked'} <= self.shots
                arrival=p.get_actor_location()
                self.landing_check=dict(harbor=self.docked.to_tuple(),dungeon=arrival.to_tuple(),delta_cm=(self.docked-arrival).length())
                assert self.landing_check['delta_cm']<15,self.landing_check
                assert abs(p.get_actor_location().z)<230 and secs<6
                assert not any(a.actor_has_tag('ExpeditionCage') or a.get_actor_label().startswith('体积云边界') for a in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor))
            if self.idx in (3, 4, 14, 15, 24) and getattr(self,'checked_stats',None)!=self.idx:
                pc=u.GameplayStatics.get_player_controller(w,0)
                asc=u.AbilitySystemLibrary.get_ability_system_component(p)
                widget=u.get_default_object(u.WidgetLibrary).call_method('Create',args=(w,u.AscendAbilitySystemWidget.static_class(),pc))
                assert widget.initialize_ability_system_widget(asc)
                if self.idx in (3,14) and getattr(self,'departure_step',None)!=self.idx:
                    tag=u.GameplayTag()
                    tag.import_text('(TagName="SetByCaller.Damage")')
                    spec=asc.make_outgoing_spec(u.AscendMagicDamageEffect,1,asc.make_effect_context())
                    spec=u.AbilitySystemLibrary.assign_tag_set_by_caller_magnitude(spec,tag,17)
                    asc.apply_gameplay_effect_spec_to_self(spec)
                    if self.idx==3:
                        assert d.perform('使用月露药水')
                    assert 0 < widget.get_current_mana() < widget.get_max_mana()
                    assert 0 < widget.get_current_health() < widget.get_max_health()
                    self.departure_step=self.idx
                self.checked_stats=self.idx
                values=(widget.get_current_health(),widget.get_current_mana(),str(p.get_component_by_class(u.AscendElementComponent).get_element()))
                if self.idx in (3,14):
                    self.departure=values
                elif self.idx in (4,15):
                    assert self.departure==values,(self.departure,values)
                    self.results.append(dict(arrival=w.get_name(),health=values[0],energy=values[1],element=values[2]))
                else:
                    assert not p.is_dead() and widget.get_current_health()==widget.get_max_health()
            if self.idx==4 and not getattr(self,'crossed',False):
                if not hasattr(self,'door_start'):
                    p.set_actor_location(u.Vector(0,-1310,105),False,True)
                    self.door_start=now
                    return
                assert now-self.door_start<15,'Unable to walk through first room door'
                assert not any(a.actor_has_tag('ExpeditionRoomVisibility') for a in u.GameplayStatics.get_all_actors_of_class(w,u.PostProcessVolume))
                y=p.get_actor_location().y
                if y > -1600:
                    p.add_movement_input(u.Vector(0,-1,0),1,True)
                    self.next=now
                    return
                assert p.get_actor_location().y < -1450
                gates=[g for g in u.GameplayStatics.get_all_actors_of_class(w,u.StaticMeshActor) if g.actor_has_tag('ExpeditionCombatGate') and g.get_actor_enable_collision()]
                wave=[e for e in u.GameplayStatics.get_all_actors_of_class(w,u.AscendEnemyCharacter) if not e.is_dead()]
                if not getattr(self,'tested_gate_wave',False):
                    if not wave:return
                    assert gates and all(e.get_controller() for e in wave)
                    path=u.NavigationSystemV1.find_path_to_location_synchronously(w,wave[0].get_actor_location(),p.get_actor_location(),wave[0])
                    if not path or not path.is_valid() or path.is_partial():
                        assert now-self.door_start<14,'No complete navigation path from spawned enemy to player'
                        return
                    h=u.SystemLibrary.capsule_trace_single(w,u.Vector(0,-1590,100),u.Vector(0,-1310,100),42,88,u.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[p],u.DrawDebugTrace.NONE,True)
                    assert h and h.to_tuple()[9] in gates,'Entered room but its doorway is passable'
                    u.SystemLibrary.execute_console_command(w,'Shot showui filename="'+str(self.report.parent/'Screenshots/Expedition_LockedRoom.png')+'" -nosuffix')
                    for enemy in wave:
                        if not enemy.is_dead():assert u.AscendMagicUITestLibrary.apply_player_progression_damage(enemy,100000)
                    self.tested_gate_wave=True
                    self.next=now+.6
                    return
                assert not gates and not wave,'Room did not unlock after lethal gameplay damage'
                dest=self.report.parent/'Screenshots/Expedition_NextRoom.png'
                u.SystemLibrary.execute_console_command(w,'Shot filename="'+str(dest)+'" -nosuffix')
                self.capture_minimap=True
                self.crossed=True
                self.next=now+.65
                return
            if getattr(self,'capture_minimap',False):
                dest=self.report.parent/'Screenshots/Expedition_MiniMap.png'
                u.SystemLibrary.execute_console_command(w,'Shot showui filename="'+str(dest)+'" -nosuffix')
                self.capture_minimap=False
                self.next=now+.6
                return
            loc=points[0].get_actor_location()+u.Vector(0,0,92)
            if not p.is_dead() and (p.get_actor_location()-loc).length()>80:
                p.set_actor_location(loc,False,True)
                self.moved_at=(self.idx,secs)
                return
            moved=getattr(self,'moved_at',None)
            if moved and moved[0]==self.idx and secs-moved[1]<.35:return
            if key in ('Fight','Camp') and key not in self.shots:
                self.shots.add(key)
                dest=self.report.parent/'Screenshots'/('Expedition_'+key+'.png')
                u.SystemLibrary.execute_console_command(w,'Shot filename="'+str(dest)+'" -nosuffix')
                self.next=now+.55
                return
            if action=='@combat':
                wave=u.GameplayStatics.get_all_actors_of_class(w,u.AscendEnemyCharacter)
                if not wave:return
                for e in wave:
                    if not e.is_dead():assert u.AscendMagicUITestLibrary.apply_player_progression_damage(e,100000)
            elif action=='@death': p.die()
            elif key=='Lift':
                if getattr(self,'lift_press',None)!=self.idx:
                    assert '乘梯下潜' in d.get_display()
                    u.SystemLibrary.execute_console_command(w,'Input.+key Gamepad_FaceButton_Bottom')
                    self.lift_press=self.idx
                    self.next=now+.35
                    return
                u.SystemLibrary.execute_console_command(w,'Input.-key Gamepad_FaceButton_Bottom')
                assert '升降梯下行中' in d.get_display(),d.get_display()
            elif not d.perform(action):raise RuntimeError(action+' / '+d.get_display())
            self.results.append(dict(map=w.get_name(),action=action,status=d.get_display()))
            self.idx+=1;self.next=now+.6;self.write('running')
            if self.idx==len(self.steps):self.finish('passed')
        except Exception:self.finish('failed',traceback.format_exc())
check=Check()
