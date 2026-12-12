"""Exercise the actual eight-way Archer dodge input, montage selection and capsule movement."""
from pathlib import Path
import math,unreal
source=Path(unreal.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={}
exec(compile(source.read_text(encoding='utf-8-sig').partition('unreal._archer_select_check=')[0],str(source),'exec'),scope)
class DodgeCheck(scope['CharacterCheck']):
    def run(self):
        self.report['fixture']='Archer player BP, eight directional Enhanced Input dodge edges in isolated PIE'
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'world',150)
        yield from self.select(2,'Archer')
        unreal.WidgetLibrary.set_focus_to_game_viewport()
        assert unreal.AscendMagicUITestLibrary.prepare_scroll_casting_platform()
        yield from self.delay(.5)
        origin=self.hero.get_actor_location()
        body=self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        anim=body.get_anim_instance()
        profile=self.combat.get_editor_property('profile')
        clips=list(profile.dodge.directional)
        assert len(clips)==8 and len(set(clips))==8,'The saved player profile must provide eight distinct dodge montages'
        exits=list(profile.dodge.get_editor_property('move_recovery'))
        assert len(exits)==8 and len(set(exits))==8
        b=unreal.load_asset('/Game/Input/Actions/IA_GamepadDodge')
        def press(action,x,y=0):
            self.inputs.inject_input_vector_for_action(action,unreal.Vector(x,y,0),[],[])
        def now():return unreal.GameplayStatics.get_time_seconds(self.world)
        for i,clip in enumerate(clips):
            self.hero.set_actor_location(origin,False,True)
            press(self.move_action,0,1)
            yield
            cam=unreal.GameplayStatics.get_player_camera_manager(self.world,0).get_camera_rotation().yaw
            yaw=cam-(i-4)*45
            self.hero.set_actor_rotation(unreal.Rotator(yaw=yaw),True)
            start=self.hero.get_actor_location()
            hip_start=body.get_socket_location('pelvis').z-start.z
            hip_drop=0.
            press(self.move_action,0,1)
            press(b,1)
            yield
            assert anim.get_current_active_montage()==clip,(i,anim.get_current_active_montage(),clip)
            begin=now()
            while now()-begin<.15:
                press(self.move_action,0,1)
                yield
                hip_drop=max(hip_drop,hip_start-(body.get_socket_location('pelvis').z-self.hero.get_actor_location().z))
            heading=abs((self.hero.get_actor_rotation().yaw-yaw+180)%360-180)
            assert hip_drop>4,(i,hip_drop,'Dodge pose did not reach the player mesh')
            press(self.move_action,0,0)
            yield from self.wait(lambda:now()-begin>=profile.dodge.duration+.16,'land and brake',3)
            travel=self.hero.get_actor_location()-start
            along=travel.x*math.cos(math.radians(cam))+travel.y*math.sin(math.radians(cam))
            target_distance=profile.dodge.duration*profile.dodge.speed
            assert target_distance*.93<along<target_distance+90 and travel.length()<target_distance+95,(i,along,travel)
            assert heading<8,(i,heading,'character turned away from directional dodge pose')
            assert anim.get_current_active_montage()==clip and abs(anim.montage_get_play_rate(clip)-profile.dodge.recovery_play_rate)<.2,'Neutral stick should ease into the planted recovery'
            self.case(clip.get_name(),travel=along,heading_error=heading,hip_drop_cm=hip_drop)
            yield from self.wait(lambda:anim.get_current_active_montage()!=clip,'finish planted recovery',3)
        for i,clip in enumerate(clips):
            self.hero.set_actor_location(origin,False,True)
            press(self.move_action,0,1)
            yield
            cam=unreal.GameplayStatics.get_player_camera_manager(self.world,0).get_camera_rotation().yaw
            self.hero.set_actor_rotation(unreal.Rotator(yaw=cam-(i-4)*45),True)
            press(self.move_action,0,1)
            press(b,1)
            yield
            assert anim.get_current_active_montage()==clip
            begin=now()
            last_hip=body.get_socket_location('pelvis').z-self.hero.get_actor_location().z
            while anim.get_current_active_montage()!=exits[i]:
                assert anim.get_current_active_montage()==clip,'Lost the dodge pose before the running exit'
                assert now()-begin<profile.dodge.duration+.35,(i,anim.get_current_active_montage(),'Missed moving recovery')
                press(self.move_action,0,1)
                if i%2==0:press(b,1)
                last_hip=body.get_socket_location('pelvis').z-self.hero.get_actor_location().z
                yield
            pos=anim.montage_get_position(exits[i])
            assert .6<pos<1.15,(i,pos,'Must enter after takeoff')
            seam=abs(body.get_socket_location('pelvis').z-self.hero.get_actor_location().z-last_hip)
            assert seam<15,(i,seam,'Pelvis jumped at the switch to running')
            if i==4:
                heavy=unreal.load_asset('/Game/Input/Actions/IA_GamepadHeavyAttack')
                press(heavy,1)
                yield
                assert anim.get_current_active_montage()==profile.get_editor_property('bow_draw_montage'),'Draw input lost during recovery'
                self.director.toggle_menu_for_world(self.world)
                self.director.close_menu()
                press(heavy,0)
            press(self.move_action,0,0)
            press(b,0)
            yield from self.delay(.85)
            assert anim.get_current_active_montage() not in clips+exits
            self.case('Moving exit '+exits[i].get_name(),entry_seconds=pos,pelvis_step_cm=seam)
unreal._archer_dodge_check=DodgeCheck('ArcherDodgePIE.json')
