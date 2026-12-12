"""Exercise real montage ticks and notifications with the active Saber pawn in PIE."""
import json
import time
import traceback
from pathlib import Path
import unreal


class BranchCheck:
    def __init__(self):
        self.level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        assert not self.level.is_in_play_in_editor()
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.phase = 'startup'
        self.deadline = time.monotonic()+150
        self.report = {'status':'running','cases':[]}
        self.cases = [('early_rapid',9), ('window',9), ('stop_after_light_four',5), ('stop_branch_one',6), ('stop_branch_three',8), ('cancel_branch',6)]
        self.case_index = -1
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        self.level.editor_request_begin_play()

    def finish(self, error=None):
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.report.update(status='failed' if error else 'passed',error=error)
        Path(unreal.Paths.project_saved_dir(),'SaberLightFourthHeavyPIE.json').write_text(json.dumps(self.report,indent=2),encoding='utf-8')
        self.level.editor_request_end_play()
        if hasattr(unreal, '_saber_qa_throttle_before'):
            settings = unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
            settings.set_editor_property('bThrottleCPUWhenNotForeground',unreal._saber_qa_throttle_before)
            del unreal._saber_qa_throttle_before
        print('SABER_BRANCH_PIE', self.report['status'], error)

    def next_case(self):
        self.case_index += 1
        if self.case_index == len(self.cases):
            self.finish()
            return
        self.combat.cancel_attack()
        self.mode,self.last_index = self.cases[self.case_index]
        self.row = {'mode':self.mode,'montages':[]}
        self.report['cases'].append(self.row)
        self.index = 0
        self.pressed = False
        self.phase = 'start'
        self.until = time.monotonic()+.5

    def tick(self, dt):
        try:
            assert time.monotonic()<self.deadline, self.phase
            world = self.editor.get_game_world()
            if not world:
                return
            if self.phase == 'startup':
                pc = unreal.GameplayStatics.get_player_controller(world,0)
                if not pc or not pc.get_controlled_pawn():
                    return
                self.hero = pc.get_controlled_pawn()
                self.hero.disable_input(pc)
                self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
                assert self.combat and len(self.combat.profile.light_fourth_heavy_follow_ups)==4
                profile = self.combat.profile
                self.report['profile'] = profile.get_path_name()
                self.anim = self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
                self.stages = list(profile.light_attacks[:3])+list(profile.light_third_follow_ups)+[profile.light_attacks[3]]+list(profile.light_fourth_heavy_follow_ups)
                assert len(self.stages)==10
                for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
                    controller = enemy.get_controller()
                    brain = controller.get_component_by_class(unreal.BrainComponent) if controller else None
                    if brain:
                        brain.stop_logic('Saber branch regression')
                    enemy.set_actor_enable_collision(False)
                self.next_case()
            elif self.phase == 'start':
                if time.monotonic()<self.until:
                    return
                if not self.combat.request_attack(False):
                    return
                self.phase = 'chain'
            elif self.phase == 'chain':
                # Held movement must not steal the already buffered next attack.
                if self.mode=='early_rapid' and self.index>=2:
                    self.hero.add_movement_input(unreal.Vector(0,1,0),1.,True)
                active = self.anim.get_current_active_montage()
                expected = self.stages[self.index].montage
                # Existing 180-200 ms third-light slices can use the component's
                # next-tick completion fallback. Record that separately; the new
                # fourth-light/heavy branch must transition while still playing.
                if active is None and self.pressed and self.index < 5:
                    self.row['legacy_completion_fallback_frames'] = self.row.get('legacy_completion_fallback_frames',0)+1
                    assert self.row['legacy_completion_fallback_frames'] <= 3
                    return
                if active != expected:
                    assert self.pressed and self.index < self.last_index and active == self.stages[self.index+1].montage, (self.mode,self.index,str(active))
                    self.index += 1
                    self.pressed = False
                    expected = active
                name = expected.get_name()
                if not self.row['montages'] or self.row['montages'][-1]!=name:
                    self.row['montages'].append(name)
                assert self.combat.is_attacking()
                if self.index==self.last_index:
                    if self.mode=='cancel_branch':
                        assert self.combat.request_attack(True)
                        self.combat.cancel_attack()
                        self.row['directional_dodge_played'] = self.hero.play_dodge_animation(unreal.Vector(0,1,0))
                        self.phase='cancelled'
                        self.until=time.monotonic()+.8
                    else:
                        self.phase='stopping'
                    return
                if self.pressed:
                    return
                if self.index==5 and not self.row.get('final_light_mash_preserved'):
                    for _ in range(5):
                        assert self.combat.request_attack(False)
                    assert self.anim.get_current_active_montage()==expected
                    self.row['final_light_mash_preserved']=True
                position = self.anim.montage_get_position(expected)
                events = [e for e in unreal.AnimationLibrary.get_animation_notify_events(expected) if isinstance(e.notify_state_class,unreal.AscendMeleeWindow)]
                gate = max(unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e)+unreal.AnimationLibrary.get_anim_notify_event_duration(e) for e in events)
                if self.mode=='window' and position<gate+.015:
                    return
                heavy = self.index+1>=6
                assert self.combat.request_attack(heavy)
                self.pressed=True
                if self.index==5 and self.anim.get_current_active_montage()==expected:
                    assert self.combat.request_attack(False)
                    self.row['heavy_survived_extra_light']=True
                if self.mode=='early_rapid' and position<gate-.02:
                    assert self.combat.request_attack(heavy) and self.combat.request_attack(heavy)
                    assert self.anim.get_current_active_montage()==expected
            elif self.phase=='stopping':
                if self.combat.is_attacking():
                    # UE excludes a naturally blending-out montage from the
                    # active query before its completion delegate ends GAS.
                    assert self.anim.get_current_active_montage() in (None,self.stages[self.last_index].montage)
                    return
                assert not self.combat.is_damage_window_open()
                self.row['stopped_without_extra_stage']=True
                self.next_case()
            elif self.phase=='cancelled' and time.monotonic()>=self.until:
                assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
                assert self.combat.request_attack(True)
                assert self.anim.get_current_active_montage()==self.combat.profile.heavy_attacks[0].montage
                self.row['cancel_cleared_branch']=True
                self.combat.cancel_attack()
                self.next_case()
        except Exception:
            self.finish(traceback.format_exc())


unreal._saber_branch_pie_check=BranchCheck()
