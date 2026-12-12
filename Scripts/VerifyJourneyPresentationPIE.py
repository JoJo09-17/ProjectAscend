"""Supplementary actual-viewport review of the fixed route and branch-map rendering."""
from pathlib import Path
import unreal
path=Path(unreal.Paths.project_dir(),'Scripts/VerifyTianqiongJourneyPIE.py')
source=path.read_text(encoding='utf-8-sig').split("old = getattr(unreal, '_tianqiong_journey_check'",1)[0]
exec(compile(source,str(path),'exec'),globals())

class JourneyVisualCheck(TianqiongCheck):
    def __init__(self):
        super().__init__('TianqiongJourneyVisualPIE.json')
        self.report['purpose']='Actual fixed-route and branch-map presentation after final HUD change'
        self.save()
    def run(self):
        yield from self.wait(lambda:self.ready('L_Tianqiong'),'visual_world_ready',120)
        yield from self.gamepad_facing()
        self.place(unreal.Vector(-1700,-1200,0))
        yield from self.delay(.6)
        yield from self.screenshot('station_scenery')
        self.place(unreal.Vector(16000,4900,0))
        yield from self.delay(.6)
        yield from self.screenshot('village_scenery')
        for index,bridge in enumerate(self.terrain.get_editor_property('definition').get_editor_property('bridges')):
            start=bridge.get_editor_property('start');end=bridge.get_editor_property('end')
            self.place((start+end)*.5,(end-start).rotator().yaw)
            yield from self.delay(.6)
            yield from self.screenshot('physical_bridge_'+str(index))
            assert not self.movement.is_falling()
        yield from self.stand('Record.WindmillVillage')
        yield from self.key('M')
        assert self.director.is_expanded_map()
        yield from self.screenshot('branch_map')
        yield from self.key('M')
        self.case('fixed_route_visible_with_three_bridges_and_two_map_branches')

unreal._tianqiong_journey_check=JourneyVisualCheck()
