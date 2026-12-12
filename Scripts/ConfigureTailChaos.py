import unreal,json,traceback
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny')
mesh=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter')
src=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter_PhysicsAsset')
out={'loaded':[str(x) for x in (bp,mesh,src)],'called':False}
try:
 lib=unreal.AscendMeleeEditorLibrary
 fn=getattr(lib,'configure_chaos_tail_simulation')
 out['called']=bool(fn(bp,mesh,src,unreal.Name('DEF-tail'),5))
 tail=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/PA_MuscularHornedGirl_Tail_Chaos')
 out['new_pa']=str(tail)
 out['new_constraints']=len(tail.get_constraints(True)) if tail else -1
 out['saved']=unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
except Exception as e:
 out['error']=repr(e); out['trace']=traceback.format_exc()
open('D:/JoJoEngine/ProjectAscend/Saved/ConfigureTailChaos.json','w').write(json.dumps(out,indent=2))
