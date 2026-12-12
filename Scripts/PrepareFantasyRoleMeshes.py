"""Create gameplay retarget skeletons from the isolated source rigs, without changing originals."""
import bpy,json,sys
from pathlib import Path
from mathutils import Vector
ROOT=Path('D:/JoJoEngine/ProjectAscend/ThirdPartyAssets/AnimeGoat')
report=[]
azure_archer = '--azure-archer' in sys.argv
characters = [('AzureDemonGirl','Archer')] if azure_archer else [('HellGirl','Saber'),('BlondeElfGirl','Fighter')]
for name,role in characters:
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/name/(name+'.blend')))
    rig=bpy.data.objects['Armature'];mesh=bpy.data.objects['SK_'+name]
    parents={b.name:b.parent.name if b.parent else None for b in rig.data.bones}
    keep={b.name for b in rig.data.bones if b.name.startswith('DEF-')}
    merges={}
    for side in ['L','R']:
        for limb in ['thigh','shin','upper_arm','forearm']:
            merges['DEF-'+limb+'.'+side+'.001']='DEF-'+limb+'.'+side
    keep-=set(merges)
    def resolve(b,exclude=None):
        visited=set()
        while b and b not in visited:
            visited.add(b)
            if b in merges:return merges[b]
            if b in keep and b!=exclude:return b
            alias={'head':'DEF-spine.006','ORG-face':'DEF-spine.006','root':None,'UE_Root':None}.get(b,'DEF-'+b.removeprefix('ORG-').removeprefix('MCH-'))
            if alias in keep and alias!=exclude:return alias
            b=parents.get(b)
        return 'root'
    # Merge weights from the original half-length twist segments and rigid controller attachments.
    weights={}
    for v in mesh.data.vertices:
        merged={}
        for g in v.groups:
            target=resolve(mesh.vertex_groups[g.group].name)
            merged[target]=merged.get(target,0)+g.weight
        weights[v.index]=merged
    mesh.vertex_groups.clear()
    groups={n:mesh.vertex_groups.new(name=n) for n in sorted(keep|{'root'})}
    for index,w in weights.items():
        total=sum(w.values())
        assert total>0,index
        for n,value in w.items():groups[n].add([index],value/total,'REPLACE')
    bpy.context.view_layer.objects.active=rig
    bpy.ops.object.mode_set(mode='EDIT')
    bones=rig.data.edit_bones
    parenting={n:resolve(parents[n],n) for n in keep}
    for n in list(parenting):
        seen={n};p=parenting[n]
        while p in parenting:
            if p in seen:
                parenting[n]='DEF-spine.006';break
            seen.add(p);p=parenting[p]
    # Remove all rig controls; a single root drives pelvis and auxiliary IK bones.
    for b in list(bones):
        if b.name not in keep|{'root'}:bones.remove(b)
    root=bones.get('root') or bones.new('root');root.head=(0,0,0);root.tail=(0,.1,0);root.parent=None
    for n,p in parenting.items():bones[n].use_connect=False;bones[n].parent=bones[p]
    for side in ['L','R']:
        for start,end in [('upper_arm','forearm'),('forearm','hand'),('thigh','shin'),('shin','foot')]:
            bones['DEF-'+start+'.'+side].tail=bones['DEF-'+end+'.'+side].head
    names={'DEF-spine':'pelvis','DEF-spine.001':'spine_01','DEF-spine.002':'spine_02','DEF-spine.003':'spine_03',
           'DEF-spine.004':'neck_01','DEF-spine.005':'neck_02','DEF-spine.006':'head'}
    for side,suffix in [('L','l'),('R','r')]:
        for src,dst in [('shoulder','clavicle'),('upper_arm','upperarm'),('forearm','lowerarm'),('hand','hand'),('thigh','thigh'),('shin','calf'),('foot','foot'),('toe','ball')]:
            names['DEF-'+src+'.'+side]=dst+'_'+suffix
        for finger in ['thumb','index','middle','ring','pinky']:
            for i in range(1,4):names['DEF-'+('' if finger=='thumb' else 'f_')+finger+'.%02d.'%i+side]=finger+'_%02d_'%i+suffix
    for old,new in names.items():bones[old].name=new
    for root_name in ['ik_foot_root','ik_hand_root']:
        b=bones.new(root_name);b.head=(0,0,0);b.tail=(0,.1,0);b.parent=root
    for side in ['l','r']:
        b=bones.new('ik_foot_'+side);foot=bones['foot_'+side];b.matrix=foot.matrix.copy();b.length=foot.length;b.parent=bones['ik_foot_root']
    gun=bones.new('ik_hand_gun');gun.matrix=bones['hand_r'].matrix.copy();gun.length=.1;gun.parent=bones['ik_hand_root']
    for side in ['l','r']:
        b=bones.new('ik_hand_'+side);b.matrix=bones['hand_'+side].matrix.copy();b.length=.1;b.parent=gun
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.data.animation_data_clear()
    assert [b.name for b in rig.data.bones if b.parent is None]==['root']
    # Blender renames vertex groups automatically with bones; check the complete skin after conversion.
    assert all(g.name in rig.data.bones for g in mesh.vertex_groups)
    rig.data.pose_position='REST'
    mesh.name='SK_'+name+'_'+role
    # Author the FBX skeleton in centimetres with unit object scales. A 100x root
    # works for a static bind pose but collapses FK translations during IK retargeting.
    world=mesh.matrix_world.copy();mesh.parent=None;mesh.matrix_world=world
    bpy.ops.object.select_all(action='DESELECT')
    for o in [mesh,rig]:o.scale*=100;o.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    world=mesh.matrix_world.copy();mesh.parent=rig;mesh.matrix_world=world
    bpy.context.scene.unit_settings.scale_length=.01
    bpy.ops.object.select_all(action='DESELECT');mesh.select_set(True);rig.select_set(True)
    folder=ROOT/name/'Gameplay';folder.mkdir(exist_ok=True)
    path=folder/(mesh.name+'.fbx')
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'MESH','ARMATURE'},add_leaf_bones=False,
      bake_anim=False,use_armature_deform_only=False,mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z')
    bpy.ops.wm.save_as_mainfile(filepath=str(folder/(name+'_'+role+'.blend')),compress=True)
    report.append({'name':name,'role':role,'fbx':str(path),'bones':len(rig.data.bones),'rename':names})
(ROOT/('azure_archer_manifest.json' if azure_archer else 'gameplay_manifest.json')).write_text(json.dumps(report,indent=2))
