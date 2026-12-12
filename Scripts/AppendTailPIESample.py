import unreal,json,time
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();a=next(x for x in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor) if x.get_class().get_name()=='BP_AscendFighter_C');m=a.get_component_by_class(unreal.SkeletalMeshComponent)
s={'time':time.time(),'bones':{}}
for n in ['root','pelvis','DEF-tail','DEF-tail_001','DEF-tail_002','DEF-tail_003','DEF-tail_004']:
 t=m.get_socket_transform(unreal.Name(n),unreal.RelativeTransformSpace.RTS_COMPONENT).translation;s['bones'][n]=[t.x,t.y,t.z]
p='D:/JoJoEngine/ProjectAscend/Saved/TailPIESamples.json'
try: d=json.load(open(p))
except: d=[]
d.append(s);open(p,'w').write(json.dumps(d,indent=2))
