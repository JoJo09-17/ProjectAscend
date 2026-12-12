"""Graphical PIE checks with the actual Fighter BP and isolated save profiles.

Controller attack calls and Enhanced Input movement/dodge are scripted fixtures;
this does not claim physical controller playtesting.
"""
from pathlib import Path
import unreal
assert '-nullrhi' not in unreal.SystemLibrary.get_command_line().lower()
source=Path(unreal.Paths.project_dir(),'Source/ProjectAscend/Combat/Magic/VerifyScrollProgressionPIE.py')
scope={'__name__':'fighter_3c_fixture'}
exec(compile(source.read_text(encoding='utf8').partition('\n_previous =')[0],str(source),'exec'),scope)

class FighterCheck(scope['ScrollProgressionCheck']):
    def __init__(self):
        super().__init__('Fighter3CPIE.json')
        self.report['fixture']='Actual Fighter BP on isolated PIE platform; controller attack calls and Enhanced Input movement/dodge; no physical gamepad claim'

    def active(self):
        return self.anim.get_current_active_montage()

    def reset(self):
        self.move_value=None
        self.inputs.inject_input_vector_for_action(self.move_action,unreal.Vector(),[],[])
        self.combat.cancel_attack()
        self.movement.stop_movement_immediately()
        self.hero.set_actor_location(self.origin,False,True)
        self.hero.set_actor_rotation(unreal.Rotator(),True)
        self.pc.set_control_rotation(unreal.Rotator())
        self.movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    def at_time(self,montage,t):
        return self.active()==montage and self.anim.montage_get_position(montage)>=t

    def run(self):
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'initial_world',150)
        unreal.WidgetLibrary.set_focus_to_game_viewport()
        yield from self.delay(.3)
        assert unreal.AscendMagicUITestLibrary.prepare_scroll_casting_platform()
        old=self.hero
        point=old.get_actor_location()
        old.set_actor_enable_collision(False)
        old.set_actor_hidden_in_game(True)
        old.set_actor_tick_enabled(False)
        bp=unreal.load_class(None,'/Game/Blueprints/BP_AscendFighter.BP_AscendFighter_C')
        transform=unreal.Transform(location=point)
        gameplay=unreal.get_default_object(unreal.GameplayStatics)
        pawn=gameplay.call_method('BeginDeferredActorSpawnFromClass',args=(self.world,bp,transform,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        gameplay.call_method('FinishSpawningActor',args=(pawn,transform,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
        self.pc.possess(pawn)
        yield from self.delay(.7)
        self.refresh()
        assert self.hero==pawn
        self.anim=self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
        self.profile=self.combat.get_editor_property('profile')
        assert 'MuscularHornedGirl' in self.profile.get_path_name()
        assert abs(self.movement.get_editor_property('max_acceleration')-3000)<1
        controls=self.hero.get_component_by_class(unreal.AscendPlayer3CComponent)
        assert 'DA_Player3C_Fighter' in str(controls.get_editor_property('profile'))
        self.origin=self.hero.get_actor_location()
        light=[x.get_editor_property('montage') for x in self.profile.get_editor_property('light_attacks')]
        heavy=[x.get_editor_property('montage') for x in self.profile.get_editor_property('heavy_attacks')]
        self.case('Actual Fighter BP loads its own movement/combat/camera profiles')
        self.reset()
        self.pc.fire_light_attack()
        self.pc.fire_heavy_attack(); self.pc.fire_light_attack(); self.pc.fire_heavy_attack()
        assert self.active()==light[0]
        start=unreal.GameplayStatics.get_time_seconds(self.world)
        while self.active()!=heavy[1]:
            assert self.combat.is_attacking() and self.active()==light[0], 'Idle or wrong montage between stages'
            assert unreal.GameplayStatics.get_time_seconds(self.world)-start<1.1,'Missed early buffer'
            yield
        elapsed=unreal.GameplayStatics.get_time_seconds(self.world)-start
        assert elapsed<light[0].get_play_length()
        self.case('Rapid early inputs keep one next attack and replace before animation end',seconds=elapsed)
        yield from self.wait(lambda:self.at_time(heavy[1],.46),'heavy_two_window',5)
        self.pc.fire_light_attack()
        assert self.active()==light[2]
        self.case('Input inside the combo window immediately enters light three')
        yield from self.wait(lambda:not self.combat.is_attacking(),'natural_recovery',5)
        assert not self.combat.is_damage_window_open()
        self.case('Stopping input ends the chain and clears contact')
        self.reset(); self.pc.fire_light_attack()
        yield from self.wait(lambda:self.at_time(light[0],.57),'movement_recovery_window',5)
        self.move_value=unreal.Vector(0,1,0)
        yield from self.wait(lambda:not self.combat.is_attacking(),'movement_takes_over',2)
        yield from self.delay(.25)
        speed=self.hero.get_velocity().length()
        assert speed>300, speed
        self.move_value=None
        self.inputs.inject_input_vector_for_action(self.move_action,unreal.Vector(),[],[])
        yield from self.delay(.3)
        assert self.hero.get_velocity().length()<20
        self.case('Movement cancels recovery, accelerates and stops promptly',speed_after_quarter_second=speed)
        dodge=unreal.load_asset('/Game/Input/Actions/IA_GamepadDodge')
        for kind in (False,True):
            self.reset()
            if kind:self.pc.fire_heavy_attack()
            else:self.pc.fire_light_attack()
            self.pc.fire_light_attack() # This buffer must not survive the dodge.
            yield from self.delay(.05)
            before=self.hero.get_actor_location()
            self.move_value=unreal.Vector(1,0,0)
            yield
            self.inputs.inject_input_vector_for_action(dodge,unreal.Vector(1,0,0),[],[])
            yield
            self.inputs.inject_input_vector_for_action(dodge,unreal.Vector(),[],[])
            yield from self.delay(.3)
            distance=(self.hero.get_actor_location()-before).length()
            assert not self.combat.is_attacking() and not self.combat.is_damage_window_open()
            assert distance>150,distance
            self.move_value=None
            self.inputs.inject_input_vector_for_action(self.move_action,unreal.Vector(),[],[])
            yield from self.delay(.8)
            assert not self.combat.is_attacking(),'Cancelled buffer restarted'
            self.case(('Heavy' if kind else 'Light')+' directional dodge cancels contact and queued attack',distance=distance)
        # A stationary capsule target verifies actual contact damage from the kick bone.
        self.reset()
        enemy=unreal.AscendMagicUITestLibrary.spawn_progression_test_enemy(unreal.AscendProgressionRewardKind.NORMAL)
        enemy.set_actor_location(self.origin+unreal.Vector(110,0,0),False,True)
        enemy.set_actor_tick_enabled(False)
        self.pc.fire_heavy_attack()
        yield from self.wait(lambda:self.at_time(heavy[0],.44),'right_kick_contact',5)
        yield from self.screenshot('fighter_right_kick')
        yield from self.wait(lambda:self.combat.get_hit_count()>0,'kick_hits_target',3)
        self.case('Right-foot kick produces a real hit on the stationary target',hit_count=self.combat.get_hit_count())
        enemy.destroy_actor()
        self.reset()
        assert unreal.AscendMagicUITestLibrary.set_player_elemental_energy(30.)
        assert self.combat.request_fighter_skill()
        yield from self.delay(.12)
        self.combat.cancel_attack()
        assert not self.combat.is_fighter_skill_active() and not self.combat.is_damage_window_open()
        self.case('Current Fighter rush starts and cancels cleanly')
        self.reset()
        yield from self.delay(.6)
        yield from self.screenshot('fighter_camera_idle')
        self.report['visual_review']='Screenshots await inspection; no physical gamepad feel validation'

unreal._fighter_3c_check=FighterCheck()
