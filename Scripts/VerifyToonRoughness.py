"""Transient editor-only plane/sphere captures; never save or edit assets.

Run with -ExecCmds="py D:/JoJoEngine/ProjectAscend/Scripts/VerifyToonRoughness.py"
or runpy.run_path(...). Cancel safely with unreal._jojo_roughness_capture.close().
"""
import math
import time
import traceback
import unreal


def _unit(vector):
    length = math.sqrt(vector.x ** 2 + vector.y ** 2 + vector.z ** 2)
    if length < 1e-6:
        raise RuntimeError("Degenerate capture direction")
    return vector * (1.0 / length)


class ToonRoughnessCapture:
    CAPTURE_PREFIX = "ToonRoughness_"
    CASES = (
        ("Dielectric_R0", 0.0, 0.0, (.35, .35, .35)),
        ("Dielectric_R05", 0.0, .5, (.35, .35, .35)),
        ("Dielectric_R08", 0.0, .8, (.35, .35, .35)),
        ("Dielectric_R1", 0.0, 1.0, (.35, .35, .35)),
        ("Gold_R0", 1.0, 0.0, (.83, .55, .15)),
        ("Gold_R08", 1.0, .8, (.83, .55, .15)),
    )

    def __init__(self):
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.spawned = []
        self.saved_view = None
        self.saved_selection = None
        self.performance_settings = None
        self.saved_background_throttle = None
        self.library = None
        self.mid = None
        self.task = None
        self.stage = 0
        self.next_time = time.monotonic() + 20.0
        self.closed = False
        self.handle = unreal.register_slate_post_tick_callback(self.tick)
        unreal.log("TOON_ROUGHNESS_SCHEDULED startup_delay=20 warmup_per_case=4")

    def setup(self):
        # UE disables viewport rendering in the background by default, which
        # stalls high-res screenshot requests. Change only the in-memory setting
        # for this capture and restore it on success, cancellation or failure.
        self.performance_settings = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
        self.saved_background_throttle = self.performance_settings.get_editor_property("bThrottleCPUWhenNotForeground")
        self.performance_settings.set_editor_property("bThrottleCPUWhenNotForeground", False)
        unreal.AutomationLibrary.finish_loading_before_screenshot()
        assert unreal.SystemLibrary.get_console_variable_int_value("r.Substrate") == 0
        self.saved_view = unreal.EditorLevelLibrary.get_level_viewport_camera_info()
        assert self.saved_view, "No level viewport camera"
        self.saved_selection = list(self.actors.get_selected_level_actors())
        self.library = unreal.load_asset("/Game/Materials/Toon/DA_ToonProfiles")
        assert self.library, "Missing DA_ToonProfiles"
        self.original_profiles = str(self.library.get_editor_property("profiles"))
        unreal.log("TOON_ROUGHNESS_PROFILES_UNMODIFIED " + self.original_profiles)
        self.dirty_maps = [p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
        material = unreal.load_asset("/Game/Materials/Toon/M_ToonSurface")
        assert material, "Missing M_ToonSurface"
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        self.mid = unreal.MaterialLibrary.create_dynamic_material_instance(
            world, material, creation_flags=unreal.MIDCreationFlags.TRANSIENT)
        assert self.mid, "Could not create transient material instance"

        lights = []
        for actor in self.actors.get_all_level_actors():
            for component in actor.get_components_by_class(unreal.DirectionalLightComponent):
                if component.is_visible():
                    lights.append((float(component.get_editor_property("intensity")), component))
        if lights and max(item[0] for item in lights) > 0:
            light = max(lights, key=lambda item: item[0])[1]
            toward_light = _unit(light.get_forward_vector() * -1.0)
            unreal.log("TOON_ROUGHNESS_LIGHT " + light.get_path_name() + " L=" + str(toward_light))
        else:
            toward_light = _unit(unreal.Vector(-.4, -.5, .75))
            unreal.log_warning("TOON_ROUGHNESS_NO_DIRECTIONAL_LIGHT: fixed orientation fallback; direct highlight may be absent")

        # A moderate off-light view keeps the plane front-facing. Its normal is
        # the exact L+V half vector at the plane center, not a guessed rotation.
        seed = unreal.Vector(0, 0, 1) if abs(toward_light.z) < .9 else unreal.Vector(0, 1, 0)
        projection = toward_light.x * seed.x + toward_light.y * seed.y + toward_light.z * seed.z
        side = _unit(seed - toward_light * projection)
        toward_camera = _unit(toward_light + side * .55)
        center = unreal.Vector(0, 0, 10000)
        camera = center + toward_camera * 650.0
        rotation = unreal.MathLibrary.find_look_at_rotation(camera, center)
        right = unreal.MathLibrary.get_right_vector(rotation)
        plane_center = center - right * 240.0
        sphere_center = center + right * 360.0
        normal = _unit(toward_light + _unit(camera - plane_center))

        for mesh_name, location, mesh_rotation, scale in (
            # The plane must subtend enough view angle to cross the old 0.025
            # N.H threshold; a small plane would look uniformly highlighted.
            ("Plane", plane_center, unreal.MathLibrary.make_rot_from_z(normal), 8.0),
            ("Sphere", sphere_center, unreal.Rotator(0, 0, 0), 2.4),
        ):
            mesh = unreal.load_asset("/Engine/BasicShapes/" + mesh_name)
            assert mesh, "Missing basic mesh " + mesh_name
            actor = self.actors.spawn_actor_from_class(
                unreal.StaticMeshActor, location, mesh_rotation, transient=True)
            assert actor, "Could not spawn transient " + mesh_name
            self.spawned.append(actor)  # Track before any operation that could fail.
            component = actor.static_mesh_component
            component.set_mobility(unreal.ComponentMobility.MOVABLE)
            component.set_static_mesh(mesh)
            component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            component.set_material(0, self.mid)
            actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        self.actors.clear_actor_selection_set()
        unreal.EditorLevelLibrary.set_level_viewport_camera_info(camera, rotation)
        unreal.log("TOON_ROUGHNESS_LAYOUT plane_left sphere_right N=" + str(normal) + " camera=" + str(camera))
        unreal.AutomationLibrary.finish_loading_before_screenshot()

    def set_case(self, case):
        name, metallic, roughness, color = case
        for key, value in (("Metallic", metallic), ("Roughness", roughness),
                           ("ToonProfile", 1.0), ("ToonDetailScale", .1), ("Specular", .5)):
            self.mid.set_scalar_parameter_value(key, value)
            actual = self.mid.get_scalar_parameter_value(key)
            assert abs(actual - value) < 1e-5, (key, actual, value)
        self.mid.set_vector_parameter_value("BaseColor", unreal.LinearColor(*color, 1.0))
        unreal.log("TOON_ROUGHNESS_CASE " + name + " Metallic=" + str(self.mid.get_scalar_parameter_value("Metallic"))
                   + " Roughness=" + str(self.mid.get_scalar_parameter_value("Roughness"))
                   + " Profile=" + str(self.mid.get_scalar_parameter_value("ToonProfile"))
                   + " BaseColor=" + str(self.mid.get_vector_parameter_value("BaseColor")))

    def close(self):
        if self.closed:
            return
        self.closed = True
        self.next_time = float("inf")
        unreal.unregister_slate_post_tick_callback(self.handle)
        errors = []
        for actor in self.spawned:
            try:
                if not self.actors.destroy_actor(actor):
                    errors.append("Could not destroy own transient actor " + actor.get_path_name())
            except Exception as error:
                errors.append(str(error))
        self.spawned = []
        for restore in (
            lambda: self.performance_settings.set_editor_property("bThrottleCPUWhenNotForeground", self.saved_background_throttle) if self.saved_background_throttle is not None else None,
            lambda: self.actors.set_selected_level_actors(self.saved_selection) if self.saved_selection is not None else None,
            lambda: unreal.EditorLevelLibrary.set_level_viewport_camera_info(*self.saved_view) if self.saved_view else None,
        ):
            try:
                restore()
            except Exception as error:
                errors.append(str(error))
        if self.library and str(self.library.get_editor_property("profiles")) != self.original_profiles:
            errors.append("Profile asset changed externally during capture; not overwritten")
        if hasattr(self, "dirty_maps"):
            after = [p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
            unreal.log("TOON_ROUGHNESS_DIRTY_MAPS before=" + str(self.dirty_maps) + " after=" + str(after)
                       + " (never saved or cleared dirty flags)")
        if getattr(unreal, "_jojo_roughness_capture", None) is self:
            delattr(unreal, "_jojo_roughness_capture")
        if errors:
            raise RuntimeError("; ".join(errors))
        unreal.log("TOON_ROUGHNESS_RESTORED camera_selection_and_test_actors; no_assets_saved")

    def tick(self, delta_seconds):
        if self.closed or time.monotonic() < self.next_time:
            return
        # Loading and capture may pump Slate recursively. Reserve the stage and
        # block re-entry BEFORE invoking either operation.
        self.next_time = float("inf")
        try:
            if self.task:
                if not self.task.is_task_done():
                    if time.monotonic() - self.capture_started > 120:
                        raise RuntimeError("Screenshot task timed out")
                    self.next_time = time.monotonic() + .25
                    return
                self.task = None
            stage = self.stage
            self.stage += 1
            if stage == 0:
                self.setup()
            elif stage <= len(self.CASES) * 2:
                case = self.CASES[(stage - 1) // 2]
                if stage % 2:
                    self.set_case(case)
                else:
                    filename = self.CAPTURE_PREFIX + case[0] + ".png"
                    self.capture_started = time.monotonic()
                    self.task = unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, filename)
                    assert self.task and self.task.is_valid_task(), "Screenshot request failed: " + filename
                    unreal.log("TOON_ROUGHNESS_CAPTURE_REQUESTED " + filename)
            else:
                self.close()
                unreal.log("TOON_ROUGHNESS_COMPLETE six_cases_captured_and_restored; visual_review_required")
                return
            self.next_time = time.monotonic() + 4.0
        except Exception:
            unreal.log_error("TOON_ROUGHNESS_FAILED " + traceback.format_exc())
            try:
                self.close()
            except Exception:
                unreal.log_error("TOON_ROUGHNESS_RESTORE_FAILED " + traceback.format_exc())


if not globals().get("TOON_CAPTURE_IMPORT_ONLY", False):
    assert not getattr(unreal, "_jojo_roughness_capture", None), "A roughness capture is already active"
    unreal._jojo_roughness_capture = ToonRoughnessCapture()
