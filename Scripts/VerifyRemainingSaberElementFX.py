import unreal,json,sys
from pathlib import Path
sys.path.insert(0,str(Path(unreal.Paths.project_dir(),'Scripts')))
from SaberElementFXConfig import attacks,FIELDS,value,snapshot
assets=unreal.EditorAssetLibrary;anim=unreal.AnimationLibrary
folder='/Game/Combat/FX/Saber/Light/'
fire=unreal.load_asset(folder+'DA_SaberFX_Fire');water=unreal.load_asset(folder+'DA_SaberFX_Water')
fxset=unreal.load_asset(folder+'DA_SaberFX_Light_Set')
trail=unreal.load_asset('/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_WaterTrail')
assert fxset.elements[unreal.AscendElement.WATER]==water
profile=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
report=[]
for action,montage in attacks(profile):
 backup=unreal.load_asset(folder+'LegacyBackup/'+montage.get_name());assert backup
 before=list(anim.get_animation_notify_events(backup));after=list(anim.get_animation_notify_events(montage))
 placeholders=[e for e in after if isinstance(e.notify_state_class,unreal.AscendElementFXWindow) and str(e.notify_state_class.cue).endswith('.Effects')]
 original_after=[e for e in after if e not in placeholders]
 assert len(before)==len(original_after),(action,len(before),len(original_after))
 count=0
 for old,new in zip(before,original_after):
  for getter in (anim.get_anim_notify_event_trigger_time,anim.get_anim_notify_event_duration):assert abs(getter(old)-getter(new))<.000001,action
  source=old.notify or old.notify_state_class;dest=new.notify or new.notify_state_class
  field='bursts' if isinstance(source,unreal.AscendNinjaNiagaraNotify) else 'weapon_trails' if isinstance(source,unreal.AscendWeaponNiagaraNotify) else 'canvas_parameters' if isinstance(source,unreal.AscendNinjaParameterNotify) else None
  if field:
   assert isinstance(dest,(unreal.AscendElementFXNotify,unreal.AscendElementFXWindow)) and dest.set==fxset
   cue=fire.cues[dest.cue];copies=cue.get_editor_property(field);assert len(copies)==1
   for p in FIELDS[field]:assert value(source.get_editor_property(p))==value(copies[0].get_editor_property(p)),(action,str(dest.cue),p)
   wc=water.cues[dest.cue];assert wc.mode==cue.mode
   for f,props in FIELDS.items():
    assert len(wc.get_editor_property(f))==len(cue.get_editor_property(f))
    for w,c in zip(wc.get_editor_property(f),cue.get_editor_property(f)):
     assert w!=c
     for p in props:
      expected=value(trail) if f=='weapon_trails' and p=='niagara_system' else value(c.get_editor_property(p))
      assert value(w.get_editor_property(p))==expected,(action,str(dest.cue),p)
   count+=1
  else:assert source.get_class()==dest.get_class(),action
 for event in placeholders:
  marker=event.notify_state_class;assert marker.set==fxset
  assert snapshot(fire.cues[marker.cue])==snapshot(water.cues[marker.cue])
  assert not fire.cues[marker.cue].bursts and not fire.cues[marker.cue].weapon_trails and not fire.cues[marker.cue].canvas_parameters
 assert count or placeholders,action
 report.append(dict(action=action,migrated_events=count,empty_windows=len(placeholders)))
Path(unreal.Paths.project_saved_dir(),'RemainingSaberElementFXVerification.json').write_text(json.dumps(dict(status='passed',montages=report),indent=2),encoding='utf8')
print('SABER_REMAINING_FX_VERIFIED',report)
