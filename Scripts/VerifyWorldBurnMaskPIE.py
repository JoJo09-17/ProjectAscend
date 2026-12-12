"""Temporary PIE checks for combustion and scene/character Ninja isolation; always ends PIE."""
import os
from pathlib import Path
import sys
import time

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root.parent/'UnrealEngine/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python'))
import remote_execution
remote=remote_execution.RemoteExecution(); remote.start()
connected=False
owns_play=False
def run(code):
    result=remote.run_command(code,raise_on_failure=False)
    for out in result.get('output',[]): print(out.get('output','').strip(),flush=True)
    assert result.get('success'), result.get('result')
try:
    deadline=time.monotonic()+15
    while time.monotonic()<deadline:
        nodes=[n for n in remote.remote_nodes if os.path.normcase(os.path.realpath(n.get('project_root','')))==os.path.normcase(str(root))]
        if nodes: break
        time.sleep(.1)
    assert len(nodes)==1
    remote.open_command_connection(nodes[0]['node_id']); connected=True
    run('''import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
old_view=None
perf=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.EditorPerformanceSettings'))
old_throttle=perf.get_editor_property('bThrottleCPUWhenNotForeground')
perf.set_editor_property('bThrottleCPUWhenNotForeground',False)
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play()
''')
    owns_play=True
    time.sleep(4)
    run('''import unreal, json
from pathlib import Path
world=unreal.EditorLevelLibrary.get_pie_worlds(False)[0]
env=next(s for s in unreal.ObjectIterator(unreal.AscendEnvironmentSubsystem) if s.get_outer()==world)
assert env
hero=unreal.GameplayStatics.get_player_pawn(world,0)
assert isinstance(hero,unreal.AscendPlayerCharacter)
for enemy in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendEnemyCharacter):
    enemy.set_actor_tick_enabled(False)
    if enemy.get_controller():
        enemy.get_controller().stop_movement()
        enemy.get_controller().set_actor_tick_enabled(False)
foliage=[]
for actor in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Actor):
    for c in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
        mesh=c.get_editor_property('static_mesh')
        if mesh and '/PainterlyGrass/' in mesh.get_path_name() and c.get_instance_count(): foliage.append(c)
assert foliage, 'No authored grass loaded'
grass=foliage[0]
point=grass.get_instance_transform(0,world_space=True).translation
pose=unreal.Transform(location=point+unreal.Vector(0,0,30))
env.apply_element_box_sweep(pose,pose,unreal.Vector(70,12,40),unreal.AscendElement.FIRE,1.0/120)
player_canvases=[]
for actor in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendPlayerCharacter):
    for c in actor.get_components_by_class(unreal.FluidNinjaCppComponent):
        player_canvases.append((c,c.get_editor_property('default_preset_asset'),list(c.get_editor_property('output_materials')),c.get_editor_property('input_render_target')))
print('ENV_PIE_START',point,'grass components',len(foliage),'character canvases',len(player_canvases))
# Move the editor viewport close enough to keep the independent patch visible.
view=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
old_view=view.get_level_viewport_camera_info()
camera=point+unreal.Vector(600,-600,450)
view.set_level_viewport_camera_info(camera,unreal.MathLibrary.find_look_at_rotation(camera,point+unreal.Vector(0,0,100)))
hero_camera=hero.get_component_by_class(unreal.CameraComponent)
hero_camera.set_editor_property('absolute_location',True)
hero_camera.set_editor_property('absolute_rotation',True)
hero_camera.set_editor_property('relative_location',camera)
hero_camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(camera,point+unreal.Vector(0,0,100)))
''')
    time.sleep(2)
    run('''state=env.get_burn_state(point)
assert state.burning and state.fuel<1, str(state)
canvases=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendSceneFluidActor)
assert canvases, 'No scene-owned canvas'
assert all(a.get_class().get_name() in ('BP_SceneFire_C','BP_SceneSmoke_C') for a in canvases), 'Expected authored BP instances'
print('SCENE_BLUEPRINT_INSTANCES',[(a.get_class().get_name(),a.get_name()) for a in canvases])
for a in canvases:
    n=a.get_editor_property('ninja')
    assert n.get_owner()==a
    assert n.get_editor_property('use_render_target_as_input')
    assert n.get_editor_property('input_render_target')==a.get_editor_property('input')
    assert all(n.get_editor_property('input_render_target')!=item[3] for item in player_canvases)
    assert not n.get_editor_property('pause_sim_when_not_visible'), 'Empty transparent canvases must be allowed to start'
    assert not n.get_editor_property('camera_facing_trace_mesh')
    assert a.get_editor_property('trace_mesh').get_up_vector().z>0.999, 'Scene canvas must stay Z-up'
for c,p,m,rt in player_canvases:
    assert c.get_editor_property('default_preset_asset')==p
    assert list(c.get_editor_property('output_materials'))==m
    assert c.get_editor_property('input_render_target')==rt
print('ENV_PIE_BURNING',env.get_burning_cell_count(),'canvases',len(canvases),'fuel',state.fuel)
scene_styles=[(a.get_editor_property('ninja'),a.get_editor_property('ninja').get_editor_property('default_preset_asset')) for a in canvases]
elements=hero.get_component_by_class(unreal.AscendElementComponent)
assert elements.set_element(unreal.AscendElement.WIND), 'Player must be idle to test switching to wind'
for n,p in scene_styles: assert n.get_editor_property('default_preset_asset')==p
player_canvases=[(c,c.get_editor_property('default_preset_asset'),list(c.get_editor_property('output_materials')),c.get_editor_property('input_render_target')) for c,_,_,_ in player_canvases]
print('ENV_PIE_WIND_SWITCH_ISOLATED')
smoke=env.emit_scene_effect(point+unreal.Vector(100,0,120),unreal.AscendSceneEffect.DUST,80,1,10,unreal.Vector(0,0,100))
assert smoke>0
''')
    time.sleep(4)
    # Freshly compiled materials can delay initial render dispatches; wait for actual
    # fluid data instead of assuming a wall-clock sleep equals rendered game frames.
    for _ in range(10):
        probe=remote.run_command('''ready=[]
for a in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendSceneFluidActor):
    n=a.get_editor_property('ninja')
    if not n.get_editor_property('init_done'): continue
    rt=n.get_density_render_target()
    if rt: ready.append(max(abs(p.b) for p in unreal.RenderingLibrary.read_render_target_raw(world,rt,normalize=False))>0.001)
print('ENV_RENDER_READY' if len(ready)>=2 and all(ready) else 'ENV_RENDER_PENDING')
''',raise_on_failure=True)
        if any(x.get('output','').strip()=='ENV_RENDER_READY' for x in probe.get('output',[])): break
        time.sleep(1)
    run('''canvases=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendSceneFluidActor)
presets=set()
buffers=[]
pixels=[]
for a in canvases:
    n=a.get_editor_property('ninja')
    if not n.get_editor_property('init_done'): continue # A newly reached patch starts asynchronously.
    presets.add(n.get_editor_property('default_preset_asset').get_path_name())
    rt=n.get_density_render_target()
    assert rt
    assert rt not in buffers, 'Shared mutable simulation target'
    buffers.append(rt)
    # Read once: sparse sampling can miss a small smoke source entirely.
    values=unreal.RenderingLibrary.read_render_target_raw(world,rt,normalize=False)
    maximum=max(abs(px.b) for px in values)
    pixels.append(maximum)
    assert a.get_particle_input_count()>0, 'Niagara must export live particles to the scene canvas'
    assert a.get_editor_property('particles').get_owner()==a
    positions=a.get_particle_input_positions()
    print('ENV_PARTICLES',n.get_editor_property('default_preset_asset').get_name(),len(positions),positions[:2])
    assert all((p-point).length()<1000 for p in positions), 'Particle export lost its world-space origin'
assert len(presets)>=2, str(presets)
assert min(pixels)>0.001, str(pixels)
custom=list(grass.get_editor_property('per_instance_sm_custom_data'))
assert custom[6]>0, custom[:8]
print('ENV_PIE_GPU',pixels,'char',custom[6],'presets',presets)
mask=env.get_editor_property('burn_mask')
rect=env.get_editor_property('burn_world_rect')
assert mask
size=mask.get_editor_property('size_x')
def mask_at(p):
    x=int((p.x-rect.r)/rect.b*size); y=int((p.y-rect.g)/rect.a*size)
    assert 0<=x<size and 0<=y<size
    return unreal.RenderingLibrary.read_render_target_raw_pixel(world,mask,x,y,normalize=False)
local=mask_at(point)
assert local.r>0 and local.g>0 and local.b>=1, str(local)
assert 0<local.r/local.b<1, 'Overlapping roots must not accelerate char' 
for c in foliage:
    p=c.get_instance_transform(0,world_space=True).translation
    if (p-point).length()>400:
        outside=mask_at(p)
        assert outside.r<.001 and outside.g<.001, str((p,outside))
print('WORLD_MASK_LOCAL_AND_DISTANT_VERIFIED',local,rect)

unreal.AutomationLibrary.take_high_res_screenshot(1280,720,str(Path(unreal.Paths.project_dir())/'Saved/EnvironmentCombustion/WorldMaskBurning.png'))
''')
    time.sleep(1)
    run('''camera=point+unreal.Vector(-550,-350,320)
hero_camera.set_editor_property('relative_location',camera)
hero_camera.set_editor_property('relative_rotation',unreal.MathLibrary.find_look_at_rotation(camera,point+unreal.Vector(0,0,70)))
''')
    time.sleep(1)
    run('''for a in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.AscendSceneFluidActor):
    assert a.get_editor_property('trace_mesh').get_up_vector().z>0.999, 'Camera movement must not rotate the simulation canvas'
unreal.AutomationLibrary.take_high_res_screenshot(1280,720,str(Path(unreal.Paths.project_dir())/'Saved/EnvironmentCombustion/WorldMaskBurningReverse.png'))
''')
    time.sleep(1)
    run('''env.apply_element(point,1000,unreal.AscendElement.WATER,2)
env.stop_scene_effect(smoke)
''')
    time.sleep(1)
    run('''state=env.get_burn_state(point)
assert not state.burning and state.wetness>0
assert state.fuel<1
after_water=list(grass.get_editor_property('per_instance_sm_custom_data'))
assert after_water[6]>0 and after_water[7]<0.001, 'Water must remove the emissive rim and preserve char'
unreal.AutomationLibrary.take_high_res_screenshot(1280,720,str(Path(unreal.Paths.project_dir())/'Saved/EnvironmentCombustion/WorldMaskCharred.png'))
assert not env.update_scene_effect(smoke,point)
for c,p,m,rt in player_canvases:
    assert c.get_editor_property('default_preset_asset')==p
    assert list(c.get_editor_property('output_materials'))==m
print('ENV_PIE_VERIFIED',state)
report={'burning_cells_after_water':env.get_burning_cell_count(),'scene_presets':sorted(presets),'gpu_density_maxima':pixels,'char':custom[6],'player_canvases_unchanged':len(player_canvases),'wind_switch_isolated':True,'extinguished':not state.burning}
out=Path(unreal.Paths.project_dir())/'Saved/EnvironmentCombustion/pie.json'
view.set_level_viewport_camera_info(*old_view)
expired=env.emit_scene_effect(point,unreal.AscendSceneEffect.SMOKE,40,.2,.2,unreal.Vector(0,0,40))
''')
    deadline=time.monotonic()+30
    while time.monotonic()<deadline:
        time.sleep(1)
        status=remote.run_command('print(env.get_scene_canvas_count())',raise_on_failure=True)
        if any(item.get('output','').strip()=='0' for item in status.get('output',[])): break
    run('''assert env.get_burning_cell_count()==0
assert env.get_scene_canvas_count()==0, 'Ended sources must release their canvases after the tail'
assert not env.update_scene_effect(expired,point), 'Timed source must expire'
report['canvases_reclaimed']=True
report['timed_source_expired']=True
out.write_text(json.dumps(report,indent=2),encoding='utf-8')
print('ENV_PIE_CANVASES_RECLAIMED')
''')
finally:
    if connected and owns_play:
        try: run('''import unreal
if old_view is not None:
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(*old_view)
perf.set_editor_property('bThrottleCPUWhenNotForeground',old_throttle)
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
''')
        finally: remote.stop()
    else: remote.stop()

