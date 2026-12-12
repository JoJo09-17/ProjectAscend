"""Non-persistent editor GPU smoke test for the local wind volume.

Requires a running ProjectAscend editor with Python remote execution enabled.
Temporary actors are destroyed even when the sample check fails.
"""
import os
from pathlib import Path
import sys
import time

engine_root = Path(__file__).resolve().parents[2] / "UnrealEngine"
sys.path.insert(0, str(engine_root / "Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python"))
import remote_execution

remote = remote_execution.RemoteExecution()
remote.start()

def run(code):
    result = remote.run_command(code, raise_on_failure=True)
    for item in result.get("output", []):
        print(item.get("output", "").rstrip())

try:
    project_root = Path(__file__).resolve().parents[1]
    deadline = time.monotonic() + 60
    nodes = []
    while time.monotonic() < deadline:
        nodes = [n for n in remote.remote_nodes
                 if os.path.normcase(os.path.realpath(n.get("project_root", ""))) == os.path.normcase(str(project_root))]
        if nodes:
            break
        time.sleep(.25)
    if len(nodes) != 1:
        raise RuntimeError(f"Expected one ProjectAscend editor, found {len(nodes)}")
    remote.open_command_connection(nodes[0]["node_id"])
    run('''
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
unreal.SystemLibrary.execute_console_command(world, "r.Wind.Simulation 0")
field_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.AscendWindFieldActor, unreal.Vector(0, 0, 0))
field_actor.set_actor_label("__WindSmokeField__")
field = field_actor.get_editor_property("field")
field.set_editor_property("bUseManualCenter", True)
field.set_editor_property("ManualCenter", unreal.Vector(0, 0, 0))
field.set_editor_property("EnvironmentWind", unreal.Vector(100, 0, 0))
print("WIND_FIELD_CREATED", field.get_slice_preview())
''')
    time.sleep(2)
    run('''
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
field_actor = next(a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a.get_actor_label() == "__WindSmokeField__")
field = field_actor.get_editor_property("field")
field.update_field_once(0.016)
rt = field.get_slice_preview()
print("WIND_GRID_MIN", field.get_grid_min())
print("WIND_BEFORE", unreal.RenderingLibrary.read_render_target_pixel(world, rt, 272, 16))
print("WIND_BEFORE_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, rt, 272, 16))
assert abs(unreal.RenderingLibrary.read_render_target_raw_pixel(world, rt, 272, 16).r - 0.6) < 0.002
motor_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.AscendWindMotorActor, unreal.Vector(50, 0, 0))
motor_actor.set_actor_label("__WindSmokeMotor__")
motor = motor_actor.get_editor_property("motor")
motor.set_editor_property("Radius", 180.0)
motor.set_editor_property("Strength", 1500.0)
print("WIND_MOTOR_ACTIVE", motor.is_active())
field.update_field_once(0.016)
print("WIND_FIELD_MOTOR_COUNT", field.get_last_motor_count())
''')
    time.sleep(3)
    run('''
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
field_actor = next(a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a.get_actor_label() == "__WindSmokeField__")
field = field_actor.get_editor_property("field")
field.update_field_once(0.016)
print("WIND_AFTER", unreal.RenderingLibrary.read_render_target_pixel(world, field.get_slice_preview(), 272, 16))
print("WIND_AFTER_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 272, 16))
print("WIND_OUTSIDE_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 270, 16))
print("WIND_GRID_MIN_AFTER", field.get_grid_min())
assert field.get_last_motor_count() == 1
assert unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 272, 16).r > 0.61
assert abs(unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 270, 16).r - 0.6) < 0.002
''')
    run('''
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
actors = {a.get_actor_label(): a for a in unreal.EditorLevelLibrary.get_all_level_actors()}
field = actors["__WindSmokeField__"].get_editor_property("field")
motor = actors["__WindSmokeMotor__"].get_editor_property("motor")
motor.set_editor_property("bEnabled", False)
field.set_field_center(unreal.Vector(100, 0, 0))
field.update_field_once(0.016)
print("WIND_SHIFT_MIN", field.get_grid_min())
print("WIND_SHIFTED_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 270, 16))
print("WIND_NEW_EDGE_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 287, 16))
assert abs(field.get_grid_min().x + 1500) < 0.01
assert unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 270, 16).r > 0.61
assert abs(unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 287, 16).r - 0.6) < 0.002
unreal.SystemLibrary.execute_console_command(world, "r.Wind.Simulation 1")
field.update_field_once(0.016)
print("WIND_SIM_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 270, 16))
''')
    run('''
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
actors = {a.get_actor_label(): a for a in unreal.EditorLevelLibrary.get_all_level_actors()}
field = actors["__WindSmokeField__"].get_editor_property("field")
motor = actors["__WindSmokeMotor__"].get_editor_property("motor")
motor.set_editor_property("bEnabled", True)
unreal.SystemLibrary.execute_console_command(world, "r.Wind.Simulation 0")
blocker_actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.AscendWindMotorActor, unreal.Vector(50, 0, 0))
blocker_actor.set_actor_label("__WindSmokeBlocker__")
blocker = blocker_actor.get_editor_property("motor")
blocker.set_editor_property("Radius", 180.0)
blocker.set_editor_property("MotorType", unreal.AscendWindMotorType.BLOCKER)
field.update_field_once(0.016)
print("WIND_BLOCKER_COUNT", field.get_last_motor_count())
print("WIND_BLOCKED_RAW", unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 271, 16))
assert field.get_last_motor_count() == 2
assert abs(unreal.RenderingLibrary.read_render_target_raw_pixel(world, field.get_slice_preview(), 271, 16).r - 0.5) < 0.002
''')
finally:
    try:
        run('''
import unreal
world = unreal.EditorLevelLibrary.get_editor_world()
actors = [a for a in unreal.EditorLevelLibrary.get_all_level_actors() if a.get_actor_label() in ("__WindSmokeField__", "__WindSmokeMotor__", "__WindSmokeBlocker__")]
unreal.get_editor_subsystem(unreal.EditorActorSubsystem).destroy_actors(actors)
unreal.SystemLibrary.execute_console_command(world, "r.Wind.Simulation 1")
print("WIND_SMOKE_CLEANUP")
''')
    finally:
        remote.stop()
