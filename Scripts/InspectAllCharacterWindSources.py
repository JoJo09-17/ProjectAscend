"""Read skeletons, scales and attachment conventions before motion wind setup."""
import unreal

seen = set()
for path in unreal.EditorAssetLibrary.list_assets('/Game/Blueprints', True, False):
    if not path.rsplit('/', 1)[-1].startswith('BP_'):
        continue
    bp = unreal.load_asset(path)
    if not isinstance(bp, unreal.Blueprint) or not bp.generated_class():
        continue
    actor = unreal.get_default_object(bp.generated_class())
    if not isinstance(actor, unreal.AscendCharacterBase):
        continue
    mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
    asset = mesh.get_editor_property('skeletal_mesh_asset') if mesh else None
    melee = actor.get_component_by_class(unreal.AscendMeleeCombatComponent)
    combat = melee.get_editor_property('profile') if melee else None
    print('CHAR_SOURCE', bp.get_name(),
          'mesh', asset.get_path_name() if asset else None,
          'scale', mesh.get_editor_property('relative_scale3d') if mesh else None,
          'combat', combat.get_path_name() if combat else None)
    if combat:
        print('CHAR_WEAPONS', bp.get_name(), [(str(w.get_editor_property('bone')),
              w.get_editor_property('static_mesh').get_path_name() if w.get_editor_property('static_mesh') else None,
              str(w.get_editor_property('offset'))) for w in combat.get_editor_property('weapon_attachments')])
    if asset and asset.get_path_name() not in seen:
        seen.add(asset.get_path_name())
        print('CHAR_BONES', asset.get_name(), [str(mesh.get_bone_name(i)) for i in range(mesh.get_num_bones())])
        print('CHAR_BOUNDS', asset.get_name(), asset.get_bounds())
print('CHAR_SOURCE_PIE', len(unreal.EditorLevelLibrary.get_pie_worlds(False)))
