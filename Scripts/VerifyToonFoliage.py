"""Transient foliage checks using the existing save/restore capture harness."""
from pathlib import Path
import runpy
import unreal

base = runpy.run_path(str(Path(__file__).with_name("VerifyToonRoughness.py")),
                     init_globals={"TOON_CAPTURE_IMPORT_ONLY": True})


class FoliageCapture(base["ToonRoughnessCapture"]):
    CAPTURE_PREFIX = "ToonFoliage_"
    CASES = (("Front_R0",), ("Front_R08",), ("Back_SSS",),
             ("Back_NoSSS",), ("Back_FlippedWinding",), ("Mask_Zero",))

    def setup(self):
        super().setup()
        assert any(component.is_visible() and component.get_editor_property("intensity") > 0
                   for actor in self.actors.get_all_level_actors()
                   for component in actor.get_components_by_class(unreal.DirectionalLightComponent)), "A visible directional light is required"
        self.front_view = unreal.EditorLevelLibrary.get_level_viewport_camera_info()
        self.front_rotation = self.spawned[0].get_actor_rotation()
        material = unreal.load_asset("/Game/Materials/Toon/M_ToonFoliage")
        assert material and material.get_editor_property("two_sided")
        assert material.get_editor_property("shading_model") == unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        self.mid = unreal.MaterialLibrary.create_dynamic_material_instance(
            world, material, creation_flags=unreal.MIDCreationFlags.TRANSIENT)
        for actor in self.spawned:
            actor.static_mesh_component.set_material(0, self.mid)
        unreal.AutomationLibrary.finish_loading_before_screenshot()

    def set_case(self, case):
        name = case[0]
        for key, value in (("Roughness", 0. if name == "Front_R0" else .8),
                           ("Specular", .5), ("Opacity", .5),
                           ("OpacityMask", 0. if name == "Mask_Zero" else 1.)):
            self.mid.set_scalar_parameter_value(key, value)
            assert abs(self.mid.get_scalar_parameter_value(key) - value) < 1e-5
        self.mid.set_vector_parameter_value("BaseColor", unreal.LinearColor(.08, .22, .025, 1))
        sss = (0., 0., 0.) if name == "Back_NoSSS" else (.12, .35, .035)
        self.mid.set_vector_parameter_value("SubsurfaceColor", unreal.LinearColor(*sss, 1))
        actual_sss = self.mid.get_vector_parameter_value("SubsurfaceColor")
        assert max(abs(a - b) for a, b in zip((actual_sss.r, actual_sss.g, actual_sss.b), sss)) < 1e-5
        if name.startswith("Front"):
            unreal.EditorLevelLibrary.set_level_viewport_camera_info(*self.front_view)
            self.spawned[0].set_actor_rotation(self.front_rotation, False)
        else:
            # Reverse the view around the test center: the camera-facing plane
            # now sees the light from behind. No scene lights are edited.
            center = unreal.Vector(0, 0, 10000)
            camera = center * 2. - self.front_view[0]
            rotation = unreal.MathLibrary.find_look_at_rotation(camera, center)
            normal = base["_unit"](camera - self.spawned[0].get_actor_location())
            if name == "Back_FlippedWinding":
                normal = normal * -1.
            self.spawned[0].set_actor_rotation(unreal.MathLibrary.make_rot_from_z(normal), False)
            unreal.EditorLevelLibrary.set_level_viewport_camera_info(camera, rotation)
        unreal.log("TOON_FOLIAGE_CASE " + name + " subsurface=" + str(sss))

    def close(self):
        super().close()
        unreal.log("TOON_FOLIAGE_CAPTURE_RESTORED")


assert not getattr(unreal, "_jojo_roughness_capture", None), "A capture is already active"
unreal._jojo_roughness_capture = FoliageCapture()
