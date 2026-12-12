import unreal,json
bp=unreal.load_asset('/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Animations/MuscularHornedGirl_ABP_Fighter_Manny')
out={'bpdir':[x for x in dir(bp) if 'graph' in x.lower() or 'node' in x.lower()], 'assets':[x for x in dir(unreal) if 'BlueprintEditorLibrary' in x or 'AnimBlueprint'==x]}
open('D:/JoJoEngine/ProjectAscend/Saved/TailGraphAPI.json','w').write(json.dumps(out,indent=2))
