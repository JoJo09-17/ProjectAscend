"""Isolated graphical PIE check for free bow aim, projectile heading and physical tail motion."""
import math
from pathlib import Path
import unreal

fixture=Path(unreal.Paths.project_dir(),'Scripts/VerifyArcherPlayerHeavyPIE.py')
scope={}
exec(compile(fixture.read_text(encoding='utf-8-sig').partition('unreal._archer_select_check=')[0],str(fixture),'exec'),scope)

class AimCheck(scope['CharacterCheck']):
    def run(self):
        self.report['fixture']='Selected playable Archer, live mouse/stick aim, owned arrow velocities and simulated tail joint poses'
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'ready',150)
        yield from self.select(2,'Archer')
        unreal.WidgetLibrary.set_focus_to_game_viewport()
        assert unreal.AscendMagicUITestLibrary.prepare_scroll_casting_platform()
        body=self.hero.get_component_by_class(unreal.SkeletalMeshComponent)
        skeleton=unreal.SkeletonModifier()
        assert skeleton.set_skeletal_mesh(body.get_skeletal_mesh_asset())
        anchor=skeleton.get_bone_transform('pelvis',True).inverse_transform_location(skeleton.get_bone_transform('DEF-tail',True).translation)
        anchor_errors=[]
        anim=body.get_anim_instance()
        draw=self.combat.get_editor_property('profile').get_editor_property('bow_draw_montage')
        q=lambda:body.get_socket_transform('DEF-tail_002',unreal.RelativeTransformSpace.RTS_PARENT_BONE_SPACE).rotation
        def angle(a,b):
            return math.degrees(2*math.acos(min(1.,abs(sum(getattr(a,k)*getattr(b,k) for k in 'xyzw')))))
        def direction():
            return self.hero.get_actor_forward_vector()
        def dot(a,b): return a.x*b.x+a.y*b.y+a.z*b.z
        def button(action,x,y=0):
            self.inputs.inject_input_vector_for_action(action,unreal.Vector(x,y,0),[],[])
        def arrows():
            return [a for a in unreal.GameplayStatics.get_all_actors_of_class(self.world,unreal.AscendRangedProjectile) if a.get_owner()==self.hero]
        yield from self.delay(.7)
        pad=unreal.load_asset('/Game/Input/Actions/IA_GamepadHeavyAttack')
        for device,action in [('pad',pad),('mouse',unreal.load_asset('/Game/Input/Actions/IA_HeavyAttack'))]:
            yield from self.wait(lambda:not anim.get_current_active_montage(),'recover',8)
            old={a.get_name() for a in arrows()}
            initial=self.hero.get_actor_location()
            samples=[]
            headings=[]
            for sign in (1,-1):
                # A 180-degree change takes a fraction of a second at the
                # configured turn rate; test game time rather than frame count.
                until=unreal.GameplayStatics.get_time_seconds(self.world)+.45
                while unreal.GameplayStatics.get_time_seconds(self.world)<until:
                    button(action,1)
                    if device=='pad': button(self.move_action,sign)
                    else:
                        width,height=self.pc.get_viewport_size()
                        self.pc.set_mouse_location(int(width*(.72 if sign==1 else .28)),int(height*.50))
                    yield
                    samples.append(q())
                    pelvis=body.get_socket_transform('pelvis',unreal.RelativeTransformSpace.RTS_WORLD)
                    anchor_errors.append((pelvis.transform_location(anchor)-body.get_socket_location('DEF-tail')).length())
                assert anim.get_current_active_montage()==draw
                headings.append(direction())
            assert dot(*headings)<-.65,(device,headings)
            assert (self.hero.get_actor_location()-initial).length()<2
            if device=='pad':
                button(self.move_action,0)
                for i in range(4):
                    button(action,1)
                    yield
                assert dot(direction(),headings[-1])>.99
                swing=max(angle(samples[0],x) for x in samples)
                assert .5<swing<100,swing
                assert max(anchor_errors)<8,max(anchor_errors)
                self.case('Tail responds to aim turns and stays attached in the draw stance',degrees=swing,anchor_error_cm=max(anchor_errors))
            assert not [a for a in arrows() if a.get_name() not in old]
            button(action,0)
            def shot():
                return next((a for a in arrows() if a.get_name() not in old),None)
            yield from self.wait(shot,'actual_release',4)
            v=shot().get_velocity()
            alignment=dot(v,headings[-1])/v.length()
            assert alignment>.98,(device,alignment)
            self.case(device+' reverses aim during draw and releases along final heading',alignment=alignment)
            yield from self.delay(1.3)

unreal._azure_aim=AimCheck('AzureAimTailPIE.json')
