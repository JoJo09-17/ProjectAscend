"""Migrate the artist-authored HellGirl light chain, preserving original backups.

Only cosmetic Niagara/trail/canvas notifies are converted. Never overwrite an
existing element recipe or backup when rerun.
"""
import unreal,json
from pathlib import Path
assets=unreal.EditorAssetLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
folder='/Game/Combat/FX/Saber/Light'
def da(name,cls):
    obj=unreal.load_asset(folder+'/'+name)
    if not obj:
        factory=unreal.DataAssetFactory(); factory.set_editor_property('data_asset_class',cls)
        obj=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,cls,factory)
    assert obj
    return obj
fxset=da('DA_SaberFX_Light_Set',unreal.AscendElementFXSet)
default=da('DA_SaberFX_Default',unreal.AscendElementFXProfile)
fire=da('DA_SaberFX_Fire',unreal.AscendElementFXProfile)
profiles={unreal.AscendElement.FIRE:fire,unreal.AscendElement.NONE:default}
for element,name in ((unreal.AscendElement.WATER,'Water'),(unreal.AscendElement.THUNDER,'Thunder'),(unreal.AscendElement.WIND,'Wind'),(unreal.AscendElement.EARTH,'Earth')):
    profiles[element]=da('DA_SaberFX_'+name,unreal.AscendElementFXProfile)
if not fxset.default_profile:
    fxset.set_editor_property('default_profile',default)
    fxset.set_editor_property('elements',profiles)
else:
    existing=dict(fxset.get_editor_property('elements'))
    if existing.get(unreal.AscendElement.NONE)==fire:
        existing[unreal.AscendElement.NONE]=fxset.get_editor_property('default_profile')
        fxset.set_editor_property('elements',existing)
profile=unreal.load_asset('/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl')
attacks=[(f'Saber.Light{i+1:02d}',a) for i,a in enumerate(profile.light_attacks)]
attacks += [(f'Saber.Light03.{suffix}',a) for suffix,a in zip(('B','C'),profile.light_third_follow_ups)]
report=[]
for action,attack in attacks:
    montage=attack.montage
    backup=folder+'/LegacyBackup/'+montage.get_name()
    if not assets.does_asset_exist(backup):
        assert assets.duplicate_asset(montage.get_path_name().split('.')[0],backup)
        assert assets.save_asset(backup,False)
    count=fxset.migrate_montage(montage,fire,action)
    assert count>=0,'Conflicting recipe; preserve tuning and inspect partial migration'
    assert assets.save_loaded_asset(fire,False)
    assert assets.save_loaded_asset(montage,False)
    report.append(dict(action=action,montage=montage.get_path_name(),backup=backup,converted=count))
for element,preset in profiles.items():
    if preset not in (fire,default) and not preset.cues:
        entries={}
        for key in fire.cues:
            entry=unreal.AscendElementFXCue()
            entry.set_editor_property('mode',unreal.AscendFXOverride.INHERIT)
            entries[key]=entry
        preset.set_editor_property('cues',entries)
for asset in [fxset,default,*profiles.values()]:assert assets.save_loaded_asset(asset,False)
Path(unreal.Paths.project_saved_dir(),'SaberLightElementFXMigration.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('SABER_LIGHT_ELEMENT_FX_MIGRATED',report,'CUES',len(fire.cues))
