"""Keep source weapon offsets by giving the new bones matching gameplay socket axes."""
import unreal,json,math
from pathlib import Path
root=Path(unreal.Paths.project_dir());roles=json.loads((globals().get('report_dir', root/'Saved')/'FantasyRoleConfiguration.json').read_text());reports=[]
def qmul(a,b):
    x,y,z,w=a;X,Y,Z,W=b
    return [w*X+x*W+y*Z-z*Y,w*Y-x*Z+y*W+z*X,w*Z+x*Y-y*X+z*W,w*W-x*X-y*Y-z*Z]
def values(q):return [q.x,q.y,q.z,q.w]
for role in roles:
    original=unreal.load_asset(role['source_profile']);profile=unreal.load_asset(role['profile'])
    mesh=unreal.load_asset(role['mesh']);skeleton=mesh.get_editor_property('skeleton')
    original_attachments=original.get_editor_property('weapon_attachments')
    names={str(original.get_editor_property(n)) for n in ['weapon_bone','offhand_bone']}
    names|={str(a.get_editor_property('bone')) for a in original_attachments};names.discard('None')
    idle=next(p for p in role['animation_remap'] if p.endswith('/'+{'Saber':'Saber_Idle_Combat_Seq','Fighter':'Fighter_Idle_Combat_Seq','Archer':'Archer_AS_Idle_Combat_Seq'}[role['role']]))
    source=unreal.load_asset(idle);target=unreal.load_asset(role['animation_remap'][idle])
    options=unreal.AnimPoseEvaluationOptions()
    sp=unreal.AnimPoseExtensions.get_anim_pose_at_time(source,source.get_play_length()*.5,options)
    tp=unreal.AnimPoseExtensions.get_anim_pose_at_time(target,target.get_play_length()*.5,options)
    sockets=[mesh.get_socket_by_index(i) for i in range(mesh.num_sockets())];remap={};rows=[]
    for bone in sorted(names):
        a=unreal.AnimPoseExtensions.get_bone_pose(sp,bone,unreal.AnimPoseSpaces.WORLD)
        b=unreal.AnimPoseExtensions.get_bone_pose(tp,bone,unreal.AnimPoseSpaces.WORLD)
        q=values(b.rotation);q[:3]=[-v for v in q[:3]];delta=qmul(q,values(a.rotation))
        name='Gameplay_'+bone
        socket=next((s for s in sockets if str(s.get_editor_property('socket_name'))==name),None)
        if not socket:
            socket=unreal.new_object(unreal.SkeletalMeshSocket,outer=mesh,name=name)
            mesh.add_socket(socket,False)
            mesh.rename_socket(socket.get_editor_property('socket_name'),name)
            sockets.append(socket)
        socket.set_socket_parent(mesh,bone)
        socket.set_editor_property('relative_location',unreal.Vector(0,0,0))
        socket.set_editor_property('relative_rotation',unreal.Quat(*delta).rotator())
        socket.set_editor_property('relative_scale',unreal.Vector(1,1,1))
        remap[bone]=name;rows.append({'bone':bone,'socket':name,'rotation_xyzw':delta})
    for socket in sockets:
        if not mesh.find_socket(socket.get_editor_property('socket_name')):mesh.add_socket(socket,False)
    for prop in ['weapon_bone','offhand_bone']:
        bone=str(original.get_editor_property(prop))
        if bone in remap:profile.set_editor_property(prop,remap[bone])
    attachments=[]
    for attachment in original_attachments:
        attachment.set_editor_property('bone',remap[str(attachment.get_editor_property('bone'))])
        attachments.append(attachment)
    profile.set_editor_property('weapon_attachments',attachments)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mesh,False)
    assert unreal.EditorAssetLibrary.save_loaded_asset(profile,False)
    reports.append({'name':role['name'],'sockets':rows})
(globals().get('report_dir', root/'Saved')/'FantasyGameplaySockets.json').write_text(json.dumps(reports,indent=2))
print('FANTASY_GAMEPLAY_SOCKETS_CALIBRATED')


