"""PIE check of Face Camera rotation isolation; state changes are runtime-only."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_saved_dir())/'ProjectileCanvas'
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
assert w
p=unreal.GameplayStatics.get_player_pawn(w,0);assert p
c=p.get_component_by_class(unreal.FluidNinjaCppComponent);m=c.get_editor_property('TraceMeshComponent')
a=(out/'facecamera_action.txt').read_text().strip()
if a=='rotate':
 assert c.get_editor_property('CameraFacingTraceMesh')
 assert m.get_editor_property('absolute_rotation')
 before=m.get_world_rotation();owner_before=p.get_actor_rotation()
 p.set_actor_rotation(unreal.Rotator(pitch=owner_before.pitch,yaw=owner_before.yaw+45,roll=owner_before.roll),False)
 after=m.get_world_rotation()
 error=max(abs((getattr(after,k)-getattr(before,k)+180)%360-180) for k in ['pitch','yaw','roll'])
 p.set_actor_rotation(owner_before,False)
 assert error<0.001,error
 (out/'facecamera_rotation_verified.json').write_text(json.dumps({'absolute_rotation':True,'parent_rotation_delta':45,'canvas_rotation_error_degrees':error},indent=2))
 print('PARENT_ROTATION_ISOLATED',error)
 c.set_editor_property('CameraFacingTraceMesh',False)
elif a=='off':
 assert not m.get_editor_property('absolute_rotation')
 print('ORIGINAL_RELATIVE_ROTATION_RESTORED')
 c.set_editor_property('CameraFacingTraceMesh',True)
elif a=='on':
 assert m.get_editor_property('absolute_rotation')
 print('ABSOLUTE_ROTATION_REENABLED')
 unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
