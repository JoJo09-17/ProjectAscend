"""Both bridge traversal directions and labelled survey cameras for terrain review."""
from pathlib import Path
import unreal

path = Path(unreal.Paths.project_dir(), 'Scripts/VerifyTianqiongJourneyPIE.py')
source = path.read_text(encoding='utf-8-sig').split("old = getattr(unreal, '_tianqiong_journey_check'", 1)[0]
exec(compile(source, str(path), 'exec'), globals())

class ReverseBridge:
    def __init__(self, source):
        self.source = source
    def get_editor_property(self, name):
        return self.source.get_editor_property({'start':'end', 'end':'start'}.get(name, name))

class TerrainReview(TianqiongCheck):
    def __init__(self):
        super().__init__('TianqiongTerrainReviewPIE.json')
        self.report['survey_camera_note'] = 'Temporary wider inspection camera in actual PIE; not the gameplay camera.'
        self.save()

    def run(self):
        yield from self.wait(lambda:self.ready('L_Tianqiong'), 'terrain_world_ready', 180)
        yield from self.gamepad_facing()
        bridges = self.terrain.get_editor_property('definition').get_editor_property('bridges')
        for index, bridge in enumerate(bridges):
            yield from self.walk_bridge(bridge, 'forward_'+str(index))
            yield from self.walk_bridge(ReverseBridge(bridge), 'reverse_'+str(index))
        for index, bridge in enumerate(bridges):
            start=bridge.get_editor_property('start'); end=bridge.get_editor_property('end')
            self.place((start+end)*.5, (end-start).rotator().yaw)
            yield from self.delay(.8)
            yield from self.screenshot('gameplay_bridge_'+str(index))
        self.place(unreal.Vector(7000,3100,0))
        yield from self.delay(.8)
        yield from self.screenshot('gameplay_meadow')
        self.place(unreal.Vector(15000,4000,0))
        yield from self.delay(.8)
        yield from self.screenshot('gameplay_path_junction')
        for label, target, offset in [
            ('survey_meadow', unreal.Vector(12000,4300,0), unreal.Vector(-3500,-4500,3200)),
            ('survey_bridge', (bridges[0].get_editor_property('start')+bridges[0].get_editor_property('end'))*.5,
             unreal.Vector(-2600,-3400,2200)),
        ]:
            target=self.terrain.get_ground_location(target)
            self.place(target)
            statics=unreal.get_default_object(unreal.GameplayStatics)
            transform=unreal.Transform(location=target+offset)
            camera=statics.call_method('BeginDeferredActorSpawnFromClass',args=(self.world,
                   unreal.CameraActor.static_class(),transform,unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
                   None,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
            statics.call_method('FinishSpawningActor',args=(camera,transform,unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
            camera.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(target+offset,target),False)
            self.pc.set_view_target_with_blend(camera,0)
            yield from self.delay(1.5)
            yield from self.screenshot(label)
            self.pc.set_view_target_with_blend(self.hero,0)
            camera.destroy_actor()

old=getattr(unreal,'_tianqiong_journey_check',None)
if old and not old.closed: raise RuntimeError('Another journey check is active')
unreal._tianqiong_journey_check=TerrainReview()
