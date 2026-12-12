"""Export the supplied Yasuo blend as a UE skeletal mesh, actions, and PNG textures.

Run with Blender in background mode. The source .blend is only read, never saved.
"""
import bpy
import bmesh
import json
import math
from pathlib import Path

ROOT = Path(r'D:/JoJoEngine/ProjectAscend/ThirdPartyAssets/Yasuo')
FBX = ROOT / 'FBX'
TEX = ROOT / 'Textures'
FBX.mkdir(parents=True, exist_ok=True)
TEX.mkdir(parents=True, exist_ok=True)

rig = bpy.data.objects['model']
mesh = bpy.data.objects['Mesh_0']
actions = sorted(bpy.data.actions, key=lambda a: a.name)

# The source combines the character, weapons, spike props, and four fire props
# in one mesh. Remove only the independent spike/fire sections and their rig
# branches; the retained faces have no weights on these bones.
removed_names = {'Big_Spikes', 'Small_Spikes', 'Spikes',
                 'FireBro', 'FireBro2', 'FireBro3', 'FireBro4'}
original_materials = list(mesh.data.materials)
assert removed_names <= {mat.name for mat in original_materials}
removed_indices = {i for i, mat in enumerate(original_materials) if mat.name in removed_names}
kept_materials = [mat for mat in original_materials if mat.name not in removed_names]
assert {mat.name for mat in kept_materials} == {
    'Big_Sword', 'Body', 'Small_Sword', 'Small_Sword_Blade', 'HeadA', 'HeadB'}
old_to_new = {i: kept_materials.index(mat) for i, mat in enumerate(original_materials)
              if i not in removed_indices}
bm = bmesh.new()
bm.from_mesh(mesh.data)
removed_faces = [face for face in bm.faces if face.material_index in removed_indices]
assert len(removed_faces) == 3575, len(removed_faces)
bmesh.ops.delete(bm, geom=removed_faces, context='FACES')
bmesh.ops.delete(bm, geom=[vert for vert in bm.verts if not vert.link_faces], context='VERTS')
bm.to_mesh(mesh.data)
bm.free()
remaining_old_indices = [face.material_index for face in mesh.data.polygons]
mesh.data.materials.clear()
for material in kept_materials:
    mesh.data.materials.append(material)
for face, old_index in zip(mesh.data.polygons, remaining_old_indices):
    face.material_index = old_to_new[old_index]
mesh.data.update()

removed_bones = {bone.name for bone in rig.data.bones
                 if 'spike' in bone.name.lower() or 'fire' in bone.name.lower()}
assert len(removed_bones) == 34, len(removed_bones)
assert not any(child.name not in removed_bones for bone in rig.data.bones
               if bone.name in removed_bones for child in bone.children)
for group in list(mesh.vertex_groups):
    if group.name in removed_bones:
        mesh.vertex_groups.remove(group)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
for name in removed_bones:
    rig.data.edit_bones.remove(rig.data.edit_bones[name])
bpy.ops.object.mode_set(mode='OBJECT')
print('YASUO_PRUNED=' + json.dumps({'faces_removed': len(removed_faces),
                                     'remaining_faces': len(mesh.data.polygons),
                                     'bones_removed': len(removed_bones),
                                     'remaining_bones': len(rig.data.bones),
                                     'materials': [m.name for m in mesh.data.materials]}))
source_roots = [b.name for b in rig.data.bones if b.parent is None]

# UE requires one skeleton root. Parent the existing independent roots beneath a
# new non-deforming bone without altering their rest positions or action curves.
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
root = rig.data.edit_bones.new('UE_Root')
root.head = (0, 0, 0)
root.tail = (0, 0.1, 0)
root.use_deform = False
for name in source_roots:
    rig.data.edit_bones[name].parent = root
bpy.ops.object.mode_set(mode='OBJECT')
rig.name = 'Armature'  # UE strips Blender's conventional armature object node.
mesh.name = 'SK_Yasuo'

rig.animation_data_clear()
# The saved scene is posed at frame 1; the Flute bone is scaled to zero there.
# Export the skeletal bind pose from rest transforms, then restore animation
# evaluation separately for each action below.
for bone in rig.pose.bones:
    bone.location = (0, 0, 0)
    bone.rotation_mode = 'QUATERNION'
    bone.rotation_quaternion = (1, 0, 0, 0)
    bone.scale = (1, 1, 1)
bpy.context.view_layer.update()
print('YASUO_BIND_FLUTE_CHANNEL=' + str(tuple(rig.pose.bones['Flute'].scale)))
print('YASUO_BIND_FLUTE_SCALE=' + str(tuple(rig.pose.bones['Flute'].matrix.to_scale())))

def select(*objects):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]

def export(path, with_mesh, with_animation, start=0, end=0):
    select(rig, mesh) if with_mesh else select(rig)
    bpy.ops.export_scene.fbx(
        filepath=str(path), use_selection=True, object_types={'ARMATURE', 'MESH'},
        use_mesh_modifiers=True, mesh_smooth_type='FACE',
        add_leaf_bones=False, use_armature_deform_only=False,
        armature_nodetype='NULL', bake_anim=with_animation,
        bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False,
        bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
        use_custom_props=False, path_mode='AUTO',
        global_scale=0.01,  # Source coordinates are centimeters despite Blender's meter unit setting.
        axis_forward='-Y', axis_up='Z',
    )

mesh_path = FBX / 'SK_Yasuo.fbx'
export(mesh_path, True, False)
rig.animation_data_create()
manifest = {'source_roots': source_roots, 'mesh': str(mesh_path),
            'actions': [], 'textures': []}
for action in actions:
    rig.animation_data.action = action
    rig.animation_data.action_slot = action.slots[0]
    start = math.floor(action.frame_range[0])
    end = math.ceil(action.frame_range[1])
    bpy.context.scene.frame_start = start
    bpy.context.scene.frame_end = max(end, start + 1)
    bpy.context.scene.frame_set(start)
    name = action.name.removeprefix('yasuo_skin09_').removesuffix('_model')
    path = FBX / f'A_Yasuo_{name}.fbx'
    export(path, False, True, start, end)
    manifest['actions'].append({'name': name, 'path': str(path), 'frames': [start, end]})

for image in bpy.data.images:
    if image.name != 'yasuo__1.png' and image.packed_file and image.size[0] and image.size[1]:
        path = TEX / image.name
        image.save_render(str(path))
        manifest['textures'].append({'name': image.name, 'path': str(path), 'source': 'packed'})

source_dir = Path(r'E:/BaiduNetdiskDownload/yasuo')
for dds in sorted(source_dir.glob('*.dds')):
    if dds.stem.lower().startswith('yasuoloadscreen') or 'firebro' in dds.stem.lower():
        continue
    image = bpy.data.images.load(str(dds), check_existing=False)
    path = TEX / (dds.stem + '.png')
    image.save_render(str(path))
    manifest['textures'].append({'name': dds.stem, 'path': str(path), 'source': str(dds)})

for name in ('yasuo__1.png', 'yasuo_skin09_firebro_cm_tx.png'):
    (TEX / name).unlink(missing_ok=True)

(ROOT / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
print('YASUO_EXPORT_DONE=' + str(ROOT / 'manifest.json'))
