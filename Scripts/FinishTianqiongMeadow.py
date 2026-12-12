"""Save the current terrain preview without reapplying art tuning or touching other maps."""
import json
from pathlib import Path
import unreal

level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert not level.is_in_play_in_editor()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
assert level.load_level('/Game/Maps/Journey/L_Tianqiong')
terrain = next(a for a in actors.get_all_level_actors() if isinstance(a, unreal.AscendJourneyTerrain))
next(c for c in terrain.get_components_by_class(unreal.ProceduralMeshComponent) if c.get_name()=='JourneyTrails').set_cast_shadow(False)
definition = terrain.get_editor_property('definition')
assert not definition.get_editor_property('generate_architecture')
terrain.modify()
assert terrain.build_preview()
assert level.save_current_level()
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
report = dict(status='saved', architecture_enabled=False,
              vegetation_instances=terrain.get_vegetation_instance_count(),
              terrain_triangles=terrain.get_terrain_triangle_count(),
              route_length_cm=definition.get_main_path_length())
Path(unreal.Paths.project_saved_dir(), 'TianqiongMeadowSaved.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('MEADOW_PREVIEW_SAVED', report)
