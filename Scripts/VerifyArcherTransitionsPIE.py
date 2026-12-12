"""Sample the visible Archer mesh across movement and combat transitions in isolated PIE."""
from pathlib import Path
import math,json,unreal
source=Path(unreal.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={}
exec(compile(source.read_text(encoding='utf-8-sig').partition('unreal._archer_select_check=')[0],str(source),'exec'),scope)
class TransitionCheck(scope['CharacterCheck']):
    def run(self):
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'ready',150)
        yield from self.select(2,'Archer')
        yield from self.delay(.6)
        mesh=self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        anim=mesh.get_anim_instance()
        self.report['rotation_rate']=str(self.movement.get_editor_property('rotation_rate'))
        heavy=unreal.load_asset('/Game/Input/Actions/IA_GamepadHeavyAttack')
        dodge=unreal.load_asset('/Game/Input/Actions/IA_GamepadDodge')
        def inject(a,x,y=0):self.inputs.inject_input_vector_for_action(a,unreal.Vector(x,y,0),[],[])
        def now():return unreal.GameplayStatics.get_time_seconds(self.world)
        def capture(phase,duration,stick=(0,0),hold=False,evade=False):
            start=now();previous=None;prev_yaw=self.hero.get_actor_rotation().yaw
            max_step=max_yaw=0.; names=[]; speeds=[]
            while now()-start<duration:
                inject(self.move_action,*stick)
                inject(heavy,1 if hold else 0)
                inject(dodge,1 if evade and previous is None else 0)
                yield
                poses=[mesh.get_socket_transform(n,unreal.RelativeTransformSpace.RTS_COMPONENT).translation for n in ('pelvis','foot_l','foot_r','hand_l','hand_r')]
                yaw=self.hero.get_actor_rotation().yaw
                max_yaw=max(max_yaw,abs((yaw-prev_yaw+180)%360-180))
                if previous:
                    max_step=max(max_step,max((a-b).length() for a,b in zip(poses,previous)))
                prev_yaw=yaw;previous=poses
                montage=anim.get_current_active_montage()
                name=montage.get_name() if montage else 'base'
                if not names or names[-1]!=name:names.append(name)
                speeds.append(round(self.hero.get_velocity().length(),1))
            self.case(phase,peak_pose_step_cm=max_step,peak_turn_deg=max_yaw,montages=names,speed_range=[min(speeds),max(speeds)])
        yield from capture('run start',.4,(0,1))
        yield from capture('reverse run',.3,(0,-1))
        assert self.report['cases'][-1]['peak_turn_deg'] < 100, 'Reversal snapped the mesh in a single frame'
        yield from capture('run stop',1.6)
        yield from capture('restart',.16,(1,0))
        yield from capture('draw during run start',.6,(1,0),True)
        assert anim.get_current_active_montage()==self.combat.get_editor_property('profile').get_editor_property('bow_draw_montage')
        yield from capture('dodge from held bow',.6,(1,0),True,True)
        yield from capture('recover',1.6)
        self.pc.fire_light_attack()
        yield from capture('light one',.12)
        self.pc.fire_light_attack()
        yield from capture('light two',.45)
        self.pc.fire_light_attack()
        yield from capture('light three',.9)
        yield from capture('draw',1.,(0,1),True)
        yield from capture('release roll to movement',2.,(0,1))
unreal._archer_transitions=TransitionCheck('ArcherTransitionsPIE.json')
