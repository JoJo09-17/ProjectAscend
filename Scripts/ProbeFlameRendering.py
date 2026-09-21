"""Find what else renders the fluid flame: mesh components using the fluid output materials."""
import unreal

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
if not level_editor.is_in_play_in_editor():
    print('NOT_IN_PIE')
    raise SystemExit
world = editor.get_game_world()
if world is None:
    print('NO_GAME_WORLD')
    raise SystemExit

# Collect the flame output materials the player fluid uses, so we can spot them anywhere else.
pawn_materials = set()
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
    fluid = None
    try:
        fluid = actor.get_component_by_class(unreal.FluidNinjaCppComponent)
    except Exception:  # noqa: BLE001
        fluid = None
    if fluid is None:
        continue
    try:
        mats = list(fluid.get_editor_property('OutputMaterials'))
        index = fluid.get_editor_property('OutputMaterialSelected')
        if mats and 0 <= index < len(mats) and mats[index]:
            pawn_materials.add(mats[index].get_path_name())
            pawn_materials.add(mats[index].get_name())
    except Exception:  # noqa: BLE001
        pass
print('fluid output materials in use:', sorted(pawn_materials))

print('\n--- every mesh component whose material matches ---')
count = 0
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
    try:
        meshes = actor.get_components_by_class(unreal.StaticMeshComponent)
    except Exception:  # noqa: BLE001
        meshes = []
    for mesh in meshes or []:
        try:
            mat = mesh.get_material(0)
        except Exception:  # noqa: BLE001
            continue
        if mat is None:
            continue
        name = mat.get_name()
        path = mat.get_path_name()
        if name in pawn_materials or path in pawn_materials or any(
                key in name for key in ('Fluid', 'Fire', 'Ninja', 'Density')):
            loc = mesh.get_world_location()
            print(f'  {actor.get_name()}.{mesh.get_name()}  mat={name}  '
                  f'loc=({loc.x:.0f},{loc.y:.0f},{loc.z:.0f})  visible={mesh.is_visible()}')
            count += 1
print(f'  total: {count}')

print('\n--- player pawn meshes ---')
controller = unreal.GameplayStatics.get_player_controller(world, 0)
pawn = controller.get_controlled_pawn() if controller else None
if pawn:
    print('  pawn:', pawn.get_name(), ' at', pawn.get_actor_location())
    try:
        meshes = pawn.get_components_by_class(unreal.StaticMeshComponent)
    except Exception:  # noqa: BLE001
        meshes = []
    for mesh in meshes or []:
        mat = mesh.get_material(0)
        loc = mesh.get_world_location()
        print(f'    {mesh.get_name():40s} mat={(mat.get_name() if mat else None):30s} '
              f'loc=({loc.x:.0f},{loc.y:.0f},{loc.z:.0f})')
