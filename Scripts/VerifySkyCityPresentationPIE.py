"""Actual resources, carried shapes, platforms, seals and E/Y arbitration in one PIE.

Reuses the real montage/input/scene fixtures from the five-build acceptance.
No source/stock/damage fabrication. Teleports and Enemy.Die are explicit flow fixtures.
"""
from pathlib import Path
import unreal

base = Path(unreal.Paths.project_dir(), 'Scripts/VerifySceneElementBuildsPIE.py').resolve()
text = base.read_text(encoding='utf-8')
exec(compile(text.split("old = getattr(unreal, '_scene_element_build_check'", 1)[0], str(base), 'exec'), globals())


class SkyCityPresentationCheck(SceneElementBuildCheck):
    def __init__(self):
        super().__init__()
        self.path = Path(unreal.Paths.project_saved_dir(), 'SkyCityPresentationPIE.json').resolve()
        self.report['purpose'] = 'Scene-native resources, elemental shapes, travel platforms and actual E/Y input'
        self.save()

    def finish(self, error=None):
        super().finish(error)
        Path(unreal.Paths.project_saved_dir(), 'SceneElementBuildsPIE.json').write_text(
            json.dumps(self.report, ensure_ascii=False, indent=2), encoding='utf-8')

    def inspect_manufactured_source(self, source):
        meshes = source.get_components_by_class(unreal.StaticMeshComponent)
        visible = [c for c in meshes if c.is_visible() and not c.get_editor_property('hidden_in_game') and c.static_mesh]
        assert not any('/Engine/BasicShapes/' in c.static_mesh.get_path_name()
                       and c.static_mesh.get_name() != 'Plane' for c in visible), 'Manufactured source still uses a primitive placeholder'
        if self.element == unreal.AscendElement.WATER:
            assert any(c.static_mesh.get_name() == 'Plane' and c.get_material(0) for c in visible), 'No actual water-surface presentation'
        elif self.element == unreal.AscendElement.EARTH:
            assert visible and all('/ArtAsset/Scene/SkyIsland/Rock/' in c.static_mesh.get_path_name() for c in visible)
        else:
            fx = source.get_components_by_class(unreal.NiagaraComponent)
            yield from self.wait(lambda: any(c.get_asset() is not None and c.is_active() for c in fx),
                                 self.row['element'] + '_source_effect', 2.)
        self.row['manufactured_source_has_native_presentation'] = True
        yield from SceneElementBuildCheck.capture(self, self.row['element'] + '_manufactured_source')

    def capture(self, label):
        if (label.endswith('_carried_resource') or label.endswith('_resource_build') and self.resources.get_stock() > 0) and self.row['element'] != 'Fire':
            visuals = list(unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSceneBuildVisual))
            owned = [v for v in visuals if v.get_owner() == self.hero]
            if self.row['element'] == 'Earth':
                shards = [v for v in owned if v.get_visual_role() == unreal.AscendSceneVisualRole.CARRY]
                assert shards and all(v.uses_authored_mesh() for v in shards), 'Carried stone still has no authored mesh'
                assert all('/ArtAsset/Scene/SkyIsland/Rock/' in v.get_authored_mesh().get_path_name() for v in shards)
                self.row['authored_carried_shards'] = len(shards)
            else:
                carries = [v for v in owned if v.get_visual_role() == unreal.AscendSceneVisualRole.CARRY]
                assert carries and any(v.get_ribbon_vertex_count() > 0 for v in carries), 'Carried element lacks its actual flow/arc shape'
                self.row['carried_flow_vertices'] = sum(v.get_ribbon_vertex_count() for v in carries)
        yield from super().capture(label)
        if label == 'Wind_resource_build':
            yield from self.check_sealed_platform()

    def current_portals(self):
        return [p for p in unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.AscendSkyCityPortal)
                if p.is_sky_city_portal() and p.get_editor_property('dungeon') == self.dungeon
                and p.get_editor_property('source_room_id') == self.room_id]

    def stand_by(self, portal):
        yield from self.use_gamepad_facing()
        self.place(portal.get_actor_location() + unreal.Vector(-150, 0, 0), 0.)
        yield from self.grounded()
        self.pc.set_actor_tick_enabled(True)
        yield from self.delay(.2)

    def check_sealed_platform(self):
        portals = self.current_portals()
        assert portals
        portal = portals[0]
        assert portal.get_visual_state() == unreal.AscendSkyPortalState.SEALED and not portal.can_interact()
        assert '清除' in str(portal.get_blocked_reason()) or '封印' in str(portal.get_blocked_reason())
        for p in portals:
            assert not p.get_editor_property('blockout_header').is_visible(), 'Old portal lintel remains visible'
            base = p.get_editor_property('blockout_base')
            assert base.is_visible() and base.static_mesh.get_name() == 'SM_SkyCity_TravelDais'
            for field in ('blockout_left', 'blockout_right'):
                seal = p.get_editor_property(field)
                assert not seal.is_visible() or abs(seal.get_world_location().z - p.get_actor_location().z) < 60., 'Old tall door frame remains visible'
            assert not p.get_editor_property('portal_mesh').static_mesh
        yield from self.stand_by(portal)
        yield from SceneElementBuildCheck.capture(self, 'Portal_sealed')
        hud = unreal.WidgetLibrary.get_all_widgets_of_class(self.world, unreal.AscendSkyCityHUD, False)[0]
        hud.toggle_expanded_map()
        try:
            yield from self.delay(.1)
            yield from SceneElementBuildCheck.capture(self, 'Portal_adjacent_map')
        finally:
            hud.toggle_expanded_map()
        self.report['sealed_platform_rules'] = True

    def verify_room_exit(self):
        if self.row['element'] != 'Wind':
            return
        original_room = self.room_id
        rows = []
        for key in ('E', 'Gamepad_FaceButton_Bottom'):
            yield from self.delay(1.6)
            ready = [p for p in self.current_portals() if p.is_travel_ready()]
            portal = next((p for p in ready if p.get_editor_property('target_room_id') == original_room), ready[0])
            yield from self.stand_by(portal)
            yield from self.wait(lambda: portal.can_interact(), 'platform_focus_' + key, 5.)
            assert unreal.AscendSkyCityPortal.get_focused_available_portal(self.world) == portal
            before_mana = self.widget.get_current_mana()
            target_room = portal.get_editor_property('target_room_id')
            if key == 'E':
                yield from SceneElementBuildCheck.capture(self, 'Portal_ready_focus')
            else:
                assert self.combat.request_attack(False), 'Could not start attack before portal cancellation check'
                yield from self.delay(.04)
                self.combat.request_attack(False)  # Queue a real next swing before travelling.
            assert unreal.AscendBuildUITestLibrary.send_portal_interaction_key(key, True), 'PIE viewport does not own interaction focus'
            try:
                yield from self.delay(.08)
                assert not self.combat.is_attacking() and not self.combat.is_primary_melee_skill_active(), 'Portal key also launched an attack'
                assert self.widget.get_current_mana() == before_mana, 'Portal key also spent blue to manufacture'
            finally:
                assert unreal.AscendBuildUITestLibrary.send_portal_interaction_key(key, False)
            yield from self.wait(lambda: self.dungeon.get_editor_property('current_room_id') == target_room,
                                 'actual_portal_travel_' + key, 5.)
            assert not self.combat.is_attacking() and self.widget.get_current_mana() == before_mana
            assert not self.combat.is_damage_window_open() and not self.pc.is_move_input_ignored()
            rows.append(dict(key=key, target_room=target_room, mana_unchanged=True, no_attack=True,
                             previous_attack_cancelled=key != 'E', move_input_restored=True))
            if key == 'E':
                self.room_id = target_room
                rooms = self.dungeon.get_editor_property('rooms')
                if rooms[target_room].get_editor_property('kind') in (unreal.AscendSkyRoomKind.COMBAT, unreal.AscendSkyRoomKind.ELITE):
                    yield from self.wait(lambda: self.dungeon.get_alive_enemy_count() > 0, 'portal_target_encounter')
                    for enemy in self.freeze_enemies():
                        enemy.die()  # Explicit flow fixture to unlock the actual return platform.
                    yield from self.wait(lambda: self.flow.get_screen() == unreal.AscendBuildScreen.REWARD, 'portal_target_reward')
                    yield from self.delay(.3)
                    assert unreal.AscendBuildUITestLibrary.press_build_ui_key('Enter')
                    yield from self.wait(lambda: not unreal.GameplayStatics.is_game_paused(self.world), 'portal_target_reward_resume')
        self.report['actual_portal_key_arbitration'] = rows
        self.room_id = original_room
        assert self.dungeon.get_editor_property('current_room_id') == original_room
        yield from self.delay(.2)
        self.save()


old = getattr(unreal, '_scene_element_build_check', None)
assert old is None or old.closed
unreal._scene_element_build_check = SkyCityPresentationCheck()
