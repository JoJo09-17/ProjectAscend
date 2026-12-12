"""Check shared SkyCity rendering in the real game world, using an isolated save."""
from pathlib import Path
import runpy
import unreal

scripts = Path(unreal.Paths.project_dir(), 'Scripts')
base = (scripts / 'VerifyTianqiongJourneyPIE.py').read_text(encoding='utf-8')
exec(compile(base.split("old = getattr(unreal, '_tianqiong_journey_check'", 1)[0], str(scripts / 'VerifyTianqiongJourneyPIE.py'), 'exec'), globals())
lighting = runpy.run_path(str(scripts / 'SetupCompositionLighting.py'))


class SharedVisualCheck(TianqiongCheck):
    def __init__(self):
        super().__init__('TianqiongSkyCityVisualsPIE.json')

    def run(self):
        yield from self.wait(lambda: self.ready('L_Tianqiong'), 'ready', 180)
        self.report['fixture'] = 'Player repositioning for near/far terrain rendering; live GPU wind samples; no authored wind settings changed.'
        source = unreal.load_asset('/Game/SkyCity/DA_SkyCity')
        definition = self.terrain.get_editor_property('definition')
        assert definition.get_editor_property('sky_city_visual_source') == source
        visuals = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendLevelVisuals)
        assert len(visuals) == 1 and visuals[0].time_index == 1
        light_report = lighting['_check_actor'](visuals[0])
        self.case('Original SkyCity day preset matches all lighting components', properties=light_report['component_properties_matched'], preset=light_report['active_preset'])
        fields = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendWindFieldActor)
        assert len(fields) == 1
        field = fields[0].get_editor_property('field')
        assert tuple(getattr(field.world_size, k) for k in ('x','y','z')) == (10400.,10400.,2000.)
        motors = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendWindMotorActor)
        waves = [a for a in motors if a.get_actor_label() == 'Tianqiong_MeadowWave']
        assert len(waves) == 1
        assert waves[0].motor.profile == unreal.load_asset('/Game/Combat/Wind/DA_WindWave_SkyMeadow')
        self.case('One field and the original shared Wave DA', profile=waves[0].motor.profile.get_path_name())
        groups = [c for c in self.terrain.get_components_by_class(unreal.HierarchicalInstancedStaticMeshComponent) if c.component_has_tag('JourneyGrass')]
        assert len(groups) == len(source.get_editor_property('grass_meshes'))
        expected_meshes = {m.get_path_name() for m in source.get_editor_property('grass_meshes')}
        assert {c.static_mesh.get_path_name() for c in groups} == expected_meshes
        yield from self.delay(4)
        material_rows = []
        for group in groups:
            assert group.get_instance_count() > 0
            material = group.get_material(0)
            assert isinstance(material, unreal.MaterialInstanceDynamic)
            assert material.get_scalar_parameter_value('SkyIslandRVTEnabled') == 1
            assert material.get_scalar_parameter_value('WindFieldBound') == 1
            assert material.get_texture_parameter_value('WindVolume') == field.get_wind_volume()
            rvt = next((p.get_editor_property('parameter_value') for p in material.get_editor_property('runtime_virtual_texture_parameter_values') if str(p.get_editor_property('parameter_info').get_editor_property('name')) == 'SkyIslandGroundRVT'), None)
            assert rvt
            material_rows.append(dict(mesh=group.static_mesh.get_path_name(), count=group.get_instance_count(), material=material.get_path_name(), rvt=rvt.get_path_name()))
        self.case('Both original grass meshes receive ground RVT and live wind volume', groups=material_rows)
        # Increase ONLY the temporary diagnostic encoding range to avoid saturating
        # SkyCity's 442 cm/s ambient; the simulated wind remains unchanged.
        field.set_editor_property('preview_velocity_scale', 2000.)
        yield from self.delay(1)
        res = field.grid_resolution
        rows = []
        for _ in range(4):
            samples=[]
            for y in (40,56,72,88):
                color=unreal.RenderingLibrary.read_render_target_raw_pixel(self.world, field.get_slice_preview(), res.x//2+(res.z//2)*res.x, y, False)
                samples.append([(color.r-.5)*2000,(color.g-.5)*2000,(color.b-.5)*2000])
            rows.append(samples)
            yield from self.delay(.35)
        variation=max(abs(a-b) for first,last in zip(rows[0],rows[-1]) for a,b in zip(first,last))
        assert variation > 10, ('Wave does not change over time', rows)
        self.case('Original Wave moves over time on the GPU', maximum_change=variation, samples=rows)
        self.place(unreal.Vector(2500,800,0), 15)
        yield from self.delay(3)
        yield from self.screenshot('skycity_grass_near')
        path=Path(unreal.Paths.project_saved_dir(),'Screenshots','Journey_'+self.run_id+'_skycity_grass_scene.png').resolve()
        self.shot_task=unreal.AutomationLibrary.take_high_res_screenshot(1400,934,str(path))
        yield from self.wait(lambda:path.exists(),'scene_color_capture',30)
        self.report['screenshots']['skycity_grass_scene']=str(path)
        before=field.get_grid_min()
        self.place(unreal.Vector(96000,6000,0), 145)
        yield from self.delay(4)
        after=field.get_grid_min()
        assert abs(after.x-before.x)>80000
        self.case('Original local field follows the player across the chapter', distance_cm=(after-before).length())
        yield from self.screenshot('skycity_grass_far')
        self.report['visual_review']='pending'


old = getattr(unreal, '_tianqiong_journey_check', None)
assert not old or old.closed, 'Another Journey check is running'
unreal._tianqiong_journey_check = SharedVisualCheck()
