"""Upgrade the authored light attack Niagara notify, preserving event placement."""
import shutil
from pathlib import Path
import unreal

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(), 'Stop PIE before editing montage assets'
path = '/Game/ArtAsset/Character/HellGirl/Gameplay/Animations/HellGirl_AM_Manny_Saber_KatanaV02_Light01_01'
montage = unreal.load_asset(path)
system = unreal.load_asset('/Game/Combat/FX/NS_AttackKatana_Light001')
assert montage and system

def snapshot():
    def value(item):
        if isinstance(item, unreal.Object):
            return item.get_path_name()
        if isinstance(item, (unreal.Vector, unreal.Rotator)):
            return item.to_tuple()
        return str(item)
    result = []
    for event in unreal.AnimationLibrary.get_animation_notify_events(montage):
        notify = event.notify
        fields = None
        if isinstance(notify, unreal.AnimNotify_PlayNiagaraEffect):
            fields = {key: value(notify.get_editor_property(key)) for key in
                      ('template', 'location_offset', 'rotation_offset', 'scale', 'absolute_scale', 'attached', 'socket_name')}
        result.append((unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event),
                       unreal.AnimationLibrary.get_anim_notify_event_duration(event), fields))
    return sorted(result, key=str)

before = snapshot()
source = Path(unreal.Paths.project_content_dir()) / (path.removeprefix('/Game/') + '.uasset')
backup = Path(unreal.Paths.project_saved_dir()) / 'NinjaNotifyBackup' / source.name
backup.parent.mkdir(parents=True, exist_ok=True)
if not backup.exists():
    shutil.copy2(source, backup)
count = unreal.AscendNinjaNiagaraNotify.upgrade_montage_notifies(montage, system, False)
assert count == 1, count
assert snapshot() == before, 'Notify placement or FX transform changed'
assert unreal.EditorAssetLibrary.save_loaded_asset(montage)
print('LIGHT_NINJA_NOTIFY_UPGRADED', count, before)
