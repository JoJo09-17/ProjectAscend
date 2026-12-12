"""Inspect final travel stone materials in PIE after material-only tuning."""
from pathlib import Path
import unreal

base = Path(unreal.Paths.project_dir(), 'Scripts/VerifySceneElementBuildsPIE.py').resolve()
exec(compile(base.read_text(encoding='utf-8').split("old = getattr(unreal, '_scene_element_build_check'", 1)[0],
             str(base), 'exec'), globals())


class TravelPlatformPreview(SceneElementBuildCheck):
    def save(self):
        self.report['phase'] = self.phase
        Path(unreal.Paths.project_saved_dir(), 'TravelPlatformVisualPIE.json').write_text(
            json.dumps(self.report, ensure_ascii=False, indent=2), encoding='utf-8')

    def run(self):
        yield from self.wait(lambda: self.refresh() is not None, 'preview_world', 90.)
        unreal.GameplayStatics.open_level(self.world, self.HUB)
        yield from self.wait(lambda: self.map_ready('StarterMap'), 'preview_hub', 90.)
        crystal = next(c for c in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendElementCrystal)
                       if c.get_editor_property('element') == unreal.AscendElement.FIRE)
        self.hero.set_actor_location(crystal.get_actor_location() + unreal.Vector(110, 0, 95), False, True)
        assert unreal.AscendElementCrystal.inject_interaction_input(self.world, True)
        yield from self.delay(.3)
        assert unreal.AscendElementCrystal.inject_interaction_input(self.world, False)
        assert self.hero.get_component_by_class(unreal.AscendElementComponent).save_for_level_travel()
        unreal.GameplayStatics.open_level(self.world, self.SKY, True, 'RunSeed=' + str(self.SEED))
        yield from self.wait(lambda: self.map_ready('L_SkyCity'), 'platform_map', 120.)
        self.dungeon = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityDungeon)[0]
        self.room_id = self.dungeon.get_editor_property('current_room_id')
        self.combat = self.hero.get_component_by_class(unreal.AscendMeleeCombatComponent)
        self.movement = self.hero.get_component_by_class(unreal.CharacterMovementComponent)
        self.anim = self.hero.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
        library = unreal.get_default_object(unreal.load_class(None, '/Script/Engine.SubsystemBlueprintLibrary'))
        self.inputs = library.call_method('GetLocalPlayerSubsystem', args=(self.pc, unreal.EnhancedInputLocalPlayerSubsystem.static_class()))
        portals = [p for p in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityPortal)
                   if p.is_in_current_room() and p.get_editor_property('target_room_id') >= 0]
        assert portals
        portal = portals[0]
        yield from self.use_gamepad_facing()
        self.place(portal.get_actor_location() + unreal.Vector(-150, 0, 0))
        yield from self.grounded()
        self.pc.set_actor_tick_enabled(True)
        yield from self.wait(lambda: portal.can_interact(), 'preview_ready_platform')
        yield from self.delay(.7)
        base_mesh = portal.get_editor_property('blockout_base')
        assert base_mesh.static_mesh.get_name() == 'SM_SkyCity_TravelDais'
        assert not base_mesh.get_editor_property('override_materials')
        self.report['platform_materials'] = [base_mesh.get_material(i).get_path_name() for i in range(base_mesh.get_num_materials())]
        yield from self.capture('TravelPlatform_final_material')
        hud = unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendSkyCityHUD, False)[0]
        hud.toggle_expanded_map()
        yield from self.delay(.1)
        yield from self.capture('TravelPlatform_final_map')
        hud.toggle_expanded_map()


unreal._travel_platform_preview = TravelPlatformPreview()
