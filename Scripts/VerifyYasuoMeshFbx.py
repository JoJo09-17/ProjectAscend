"""Round-trip the pruned skeletal mesh FBX and assert only body/weapons remain."""
import bpy

bpy.ops.import_scene.fbx(filepath=r'D:/JoJoEngine/ProjectAscend/ThirdPartyAssets/Yasuo/FBX/SK_Yasuo.fbx')
meshes = [obj for obj in bpy.data.objects if obj.type == 'MESH']
rigs = [obj for obj in bpy.data.objects if obj.type == 'ARMATURE']
print('YASUO_MESH_FBX_OBJECTS', [(obj.name, len(obj.data.polygons)) for obj in meshes])
assert len(rigs) == 1, len(rigs)
mesh, rig = max(meshes, key=lambda obj: len(obj.data.polygons)), rigs[0]
materials = [mat.name for mat in mesh.data.materials]
assert set(materials) == {'Big_Sword', 'Body', 'Small_Sword', 'Small_Sword_Blade', 'HeadA', 'HeadB'}, materials
assert len(mesh.data.polygons) == 9649, len(mesh.data.polygons)
assert not any('spike' in bone.name.lower() or 'fire' in bone.name.lower() for bone in rig.data.bones)
assert len(rig.data.bones) == 95, len(rig.data.bones)
print('YASUO_MESH_FBX_OK faces=' + str(len(mesh.data.polygons)) +
      ' bones=' + str(len(rig.data.bones)) + ' materials=' + ','.join(materials))
