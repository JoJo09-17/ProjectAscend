import unreal,json
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
out={'world':str(w),'actors':[],'relative_spaces':[x for x in dir(unreal) if 'RelativeTransformSpace' in x]}
if w:
 for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.Actor):
  if 'Fighter' in a.get_class().get_name() or 'PlayerCharacter' in a.get_class().get_name():
   out['actors'].append({'name':a.get_name(),'class':a.get_class().get_name()})
open('D:/JoJoEngine/ProjectAscend/Saved/TailPIEWorld.json','w').write(json.dumps(out,indent=2))
