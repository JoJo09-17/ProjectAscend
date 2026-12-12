"""Actual viewport and movement review for the Tianqiong meadow, isolated from user save."""
from pathlib import Path
import unreal

path=Path(unreal.Paths.project_dir(),'Scripts/VerifyTianqiongJourneyPIE.py')
source=path.read_text(encoding='utf-8-sig').split("old = getattr(unreal, '_tianqiong_journey_check'",1)[0]
exec(compile(source,str(path),'exec'),globals())

class MeadowCheck(TianqiongCheck):
    def __init__(self):
        super().__init__('TianqiongMeadowPIE.json')
        self.report['purpose']='Meadow coverage, natural terrain and actual bridge movement after art repair'
        self.save()

    def finish(self,error=None):
        if error and valid(self.hero):
            self.report['failure_position']=str(self.hero.get_actor_location())
            self.report['failure_velocity']=str(self.hero.get_velocity())
            self.report['move_ignored']=self.pc.is_move_input_ignored()
        super().finish(error)

    def run(self):
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'meadow_world_ready',180)
        yield from self.gamepad_facing()
        groups=[c for c in self.terrain.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent) if c.component_has_tag('JourneyGrass') or c.get_name()=='Grass']
        groups=[c for c in groups if c.get_instance_count()>0]
        count=sum(c.get_instance_count() for c in groups)
        self.report['grass_instances']=count
        self.report['grass_cull_cm']=[c.get_editor_property('instance_end_cull_distance') for c in groups]
        self.report['triangles']=self.terrain.get_terrain_triangle_count()
        self.case('dense_meadow_present',instances=count)
        assert count>30000
        for label,point,yaw in [
            ('station',unreal.Vector(0,0,0),0),
            ('road_meadow',unreal.Vector(7000,1860,0),0),
            ('in_the_grass',unreal.Vector(7000,3100,0),0),
            ('village',unreal.Vector(15000,4000,0),0),
            ('cloud_overlook',unreal.Vector(28000,14000,0),0),
            ('lookout_camp',unreal.Vector(49000,-2000,0),0),
        ]:
            self.place(point,yaw)
            yield from self.delay(1.2)
            assert not self.movement.is_falling(),label
            yield from self.screenshot(label)
        for index,bridge in enumerate(self.terrain.get_editor_property('definition').get_editor_property('bridges')):
            start=bridge.get_editor_property('start');end=bridge.get_editor_property('end')
            self.place((start+end)*.5,(end-start).rotator().yaw)
            yield from self.delay(.7)
            yield from self.screenshot('bridge_'+str(index))
            yield from self.walk_bridge(bridge,index)
        yield from self.interact('Camp.WindwayStation')
        assert self.director.get_menu().name=='CAMP'
        yield from self.key('Escape')
        self.case('station_interaction_remains_accessible')
        self.report['visual_review']='pending manual image review'

old=getattr(unreal,'_tianqiong_journey_check',None)
if old and not old.closed: raise RuntimeError('Another journey check is active')
unreal._tianqiong_journey_check=MeadowCheck()
