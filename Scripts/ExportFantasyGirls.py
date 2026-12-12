"""Split the supplied six-character scene; run in Blender background mode."""
import bpy
import json
import re
import numpy as np
from pathlib import Path
from mathutils import Matrix, Vector

SOURCE = r'E:/BaiduNetdiskDownload/2311 -1/2311 -1/AnimeGoat Horned Fantasy Girl.blend'
OUT = Path('D:/JoJoEngine/ProjectAscend/ThirdPartyAssets/AnimeGoat')
CHARACTERS = [('GoatHornedGirl','Anime Goat Horned Fantasy Girl - Rigged'),
 ('HellGirl','Anime Demon, Stylized Hell Girl - Rigged'),
 ('AzureDemonGirl','Anime Azure Demon Girl - Rigged'),
 ('MuscularHornedGirl','Muscular Horned Fantasy Girl - Rigged'),
 ('BlondeElfGirl','Anime Blonde Elf Fantasy Girl-Rigged'),
 ('ElfAdventurer','Anime Elf Adventurer Fantasy Girl-Rigged')]

def safe(s):
    return re.sub('[^A-Za-z0-9_]+','_',s).strip('_')

manifest=[]
for name, rig_name in CHARACTERS:
    bpy.ops.wm.open_mainfile(filepath=SOURCE)
    folder=OUT/name
    folder.mkdir(parents=True,exist_ok=True)
    rig=bpy.data.objects[rig_name]
    collection=bpy.data.collections[rig_name]
    meshes=[o for o in collection.objects if o.type=='MESH']
    # Discard scene props and rig UI shapes; preserve all character geometry.
    retain=set(meshes+[rig])
    rig.animation_data_clear()
    rig.data.pose_position='REST'
    for p in rig.pose.bones:
        for c in list(p.constraints):p.constraints.remove(c)
    for c in bpy.data.collections:
        c.hide_viewport=False
    for lc in bpy.context.view_layer.layer_collection.children:
        lc.exclude=False
    for o in retain:
        o.hide_set(False); o.hide_viewport=False; o.hide_select=False
    bpy.context.view_layer.update()
    worlds={o:o.matrix_world.copy() for o in meshes}
    rigid={}
    for o in meshes:
        p=o
        while p and p!=rig:
            if p.parent_type=='BONE':
                rigid[o]=p.parent_bone; break
            p=p.parent
        o.parent=None
        o.matrix_world=worlds[o]
    for o in list(bpy.data.objects):
        if o not in retain: bpy.data.objects.remove(o,do_unlink=True)
    # Keep deform bones and the ancestor chains that define their rest transforms.
    keep={b.name for b in rig.data.bones if b.use_deform}|set(rigid.values())
    for bone_name in list(keep):
        b=rig.data.bones.get(bone_name)
        while b:
            keep.add(b.name); b=b.parent
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for b in list(rig.data.edit_bones):
        if b.name not in keep: rig.data.edit_bones.remove(b)
    roots=[b for b in rig.data.edit_bones if b.parent is None]
    if len(roots)>1:
        root=rig.data.edit_bones.new('UE_Root');root.head=(0,0,0);root.tail=(0,0,.1)
        for b in roots:b.parent=root
    bpy.ops.object.mode_set(mode='OBJECT')
    for p in rig.pose.bones:
        p.custom_shape=None
        for c in list(p.constraints):p.constraints.remove(c)
        p.matrix_basis=Matrix.Identity(4)
    rig.animation_data_clear()
    materials=sorted({m for o in meshes for m in o.data.materials if m},key=lambda m:m.name)
    matdata=[]
    uv_scales={}
    for idx,m in enumerate(materials):
        original=m.name
        nodes=m.node_tree.nodes if m.node_tree else []
        imgs=[n for n in nodes if n.type=='TEX_IMAGE' and n.image]
        primary=next((n for n in imgs if n.name=='Image Texture'), imgs[0] if imgs else None)
        # Face masks and SDF maps are not base color maps.
        if original.startswith('basic'):
            primary=next((n for n in imgs if 'skin-base' in n.image.name),primary)
        color=[.8,.8,.8,1]
        if original.startswith(('stroke','eyelashes')):color=[.008,.006,.008,1]
        elif original.startswith('Hair Shader'):
            n=nodes.get('Mix.003')
            if n:color=list(n.inputs[7].default_value)
        elif original.startswith('Horne'):
            n=nodes.get('Mix.005')
            if n:color=list(n.inputs[6].default_value)
        texture=None
        if primary:
            im=primary.image
            texture=folder/('T_'+name+'_'+str(idx)+'.png')
            if im.source=='TILED':
                tiles=[]
                for tile,packed in zip(im.tiles,im.packed_files):
                    tile_path=folder/('Source_'+str(idx)+'_'+str(tile.number)+'.png')
                    tile_path.write_bytes(packed.packed_file.data)
                    ti=bpy.data.images.load(str(tile_path))
                    tiles.append((tile.number,ti))
                size=max(max(ti.size) for _,ti in tiles)
                cols=max((num-1001)%10 for num,_ in tiles)+1
                rows=max((num-1001)//10 for num,_ in tiles)+1
                pixels=np.ones((rows*size,cols*size,4),dtype=np.float32)
                for num,ti in tiles:
                    ti.scale(size,size)
                    a=np.empty(size*size*4,dtype=np.float32);ti.pixels.foreach_get(a)
                    x=(num-1001)%10*size;y=(num-1001)//10*size
                    pixels[y:y+size,x:x+size]=a.reshape(size,size,4)
                atlas=bpy.data.images.new('Atlas_'+str(idx),width=cols*size,height=rows*size,alpha=True)
                atlas.pixels.foreach_set(pixels.ravel());atlas.filepath_raw=str(texture);atlas.file_format='PNG';atlas.save()
                uv_scales[m]=(cols,rows)
            else:
                im.filepath_raw=str(texture);im.file_format='PNG';im.save()
        m.name='M_'+name+'_'+safe(original)
        m.use_nodes=True
        m.node_tree.nodes.clear()
        p=m.node_tree.nodes.new('ShaderNodeBsdfPrincipled')
        p.inputs['Base Color'].default_value=color
        p.inputs['Roughness'].default_value=.65
        output=m.node_tree.nodes.new('ShaderNodeOutputMaterial')
        m.node_tree.links.new(p.outputs['BSDF'],output.inputs['Surface'])
        if texture:
            t=m.node_tree.nodes.new('ShaderNodeTexImage');t.image=bpy.data.images.load(str(texture))
            m.node_tree.links.new(t.outputs['Color'],p.inputs['Base Color'])
        matdata.append({'name':m.name,'source':original,'color':color,'texture':str(texture) if texture else None})
    for o in meshes:
        bpy.ops.object.select_all(action='DESELECT')
        o.select_set(True);bpy.context.view_layer.objects.active=o
        if o.data.uv_layers.active:
            uv=o.data.uv_layers.active.data
            for face in o.data.polygons:
                mat=o.data.materials[face.material_index]
                if mat in uv_scales:
                    cols,rows=uv_scales[mat]
                    for li in face.loop_indices:uv[li].uv.x/=cols;uv[li].uv.y/=rows
        for mod in list(o.modifiers):
            if mod.type=='ARMATURE':o.modifiers.remove(mod);continue
            # Inverted-hull outline modifiers are replaced by UE rendering.
            if mod.type=='SOLIDIFY' and mod.use_flip_normals:
                o.modifiers.remove(mod);continue
            if mod.type=='SUBSURF':mod.levels=min(mod.levels,1)
            if not mod.show_viewport:o.modifiers.remove(mod);continue
            if o.data.shape_keys:bpy.ops.object.shape_key_remove(all=True,apply_mix=False)
            try:bpy.ops.object.modifier_apply(modifier=mod.name)
            except RuntimeError:o.modifiers.remove(mod)
        # Rigid bone attachments need explicit skin weights for FBX/UE.
        deform_names={b.name for b in rig.data.bones}
        good_groups={g.index for g in o.vertex_groups if g.name in deform_names}
        unweighted=[v.index for v in o.data.vertices if not any(g.group in good_groups and g.weight>0 for g in v.groups)]
        if unweighted:
            bone=rigid.get(o,'DEF-spine.006' if 'hair' in o.name.lower() else 'root')
            if bone not in deform_names:bone=next(b.name for b in rig.data.bones if b.parent is None)
            group=o.vertex_groups.get(bone) or o.vertex_groups.new(name=bone)
            group.add(unweighted,1,'REPLACE')
        for g in list(o.vertex_groups):
            if g.name not in deform_names:o.vertex_groups.remove(g)
    bpy.ops.object.select_all(action='DESELECT')
    for o in meshes:o.select_set(True)
    bpy.context.view_layer.objects.active=meshes[0]
    bpy.ops.object.join()
    mesh=bpy.context.object;mesh.name='SK_'+name
    offset=rig.matrix_world.translation.copy()
    mesh.matrix_world.translation-=offset;rig.matrix_world.translation-=offset
    mod=mesh.modifiers.new('Armature','ARMATURE');mod.object=rig
    world=mesh.matrix_world.copy();mesh.parent=rig;mesh.matrix_world=world
    bpy.ops.object.select_all(action='DESELECT')
    mesh.select_set(True);rig.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.context.scene.unit_settings.system='METRIC';bpy.context.scene.unit_settings.scale_length=1
    rig.name='Armature'
    fbx=folder/('SK_'+name+'.fbx')
    bpy.ops.export_scene.fbx(filepath=str(fbx),use_selection=True,object_types={'MESH','ARMATURE'},
        add_leaf_bones=False,bake_anim=False,use_armature_deform_only=False,
        mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z',use_mesh_modifiers=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(folder/(name+'.blend')),compress=True)
    entry={'name':name,'source_rig':rig_name,'fbx':str(fbx),'mesh_parts':len(meshes),
        'vertices':len(mesh.data.vertices),'bones':len(rig.data.bones),'materials':matdata}
    manifest.append(entry)
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2))
    print('EXPORTED_CHARACTER '+json.dumps({k:v for k,v in entry.items() if k!='materials'}),flush=True)
