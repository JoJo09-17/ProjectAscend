"""Report and optionally repair level meshes left holding an orphaned preview MID.

The editor preview owns its MIDs on a transient component and restores the level materials
on every clear, so a correct run reports nothing here. This exists as a safety net for a
level saved while a preview was live: set REPAIR to the authored material path to put that
material back on every slot whose MID is owned by the transient preview component.
"""
import unreal

# Authored material the affected slots came from. None only reports; set it to repair.
REPAIR = None

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
material = unreal.load_asset(REPAIR) if REPAIR else None
if REPAIR:
    assert material, f'missing material {REPAIR}'
    print('repairing with', material.get_path_name())
else:
    print('report only: set REPAIR to an authored material path to fix what is listed')

found, repaired = [], []
for actor in actors.get_all_level_actors():
    for component in actor.get_components_by_class(unreal.MeshComponent):
        for index in range(component.get_num_materials()):
            current = component.get_material(index)
            if not isinstance(current, unreal.MaterialInstanceDynamic):
                continue
            outer = current.get_outer()
            if not (isinstance(outer, unreal.AscendMaterialControllerComponent) or 'Transient' in outer.get_path_name()):
                continue
            found.append((actor.get_actor_label(), component.get_name(), index, current.get_name()))
            if not material:
                continue
            component.set_material(index, material)
            if component.get_material(index) == material:
                repaired.append(found[-1])
            else:
                print('FAILED', found[-1])

for entry in found:
    print('ORPHAN', entry)
print('ORPHAN_SCAN_DONE', len(found), 'found', len(repaired), 'repaired')
