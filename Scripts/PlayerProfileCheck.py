import unreal,json
paths=['/Game/Characters/Players/Configuration/DA_Player_Saber','/Game/Characters/Players/Configuration/DA_Player_Fighter','/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl','/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Configuration/DA_Fighter_MuscularHornedGirl']
out={}
for p in paths:
 a=unreal.load_asset(p); row={'asset':str(a),'class':str(a.get_class()) if a else None}
 if a:
  for n in ['combat_profile','CombatProfile','combat_profile_asset','CombatProfileAsset']:
   try: row[n]=str(a.get_editor_property(n))
   except Exception: pass
 out[p]=row
open('D:/JoJoEngine/ProjectAscend/Saved/PlayerProfileCheck.json','w').write(json.dumps(out,indent=2))
