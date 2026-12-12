"""Inspect the authored branch clips and the two active Saber profiles."""
import unreal
for path in ('/Game/Combat/Melee/Profiles/DA_Saber_Manny', '/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl'):
    p = unreal.load_asset(path)
    print('PROFILE', path, p.light_attacks[3].montage.get_editor_property('skeleton').get_path_name())
    for a in p.heavy_attacks:
        print('HEAVY', a)
for i in range(1, 5):
    s = unreal.load_asset(f'/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/01_Version_01/04_Combo_Attack_04/AS_Combo_Attack_04_{i:02d}_Seq')
    print('SOURCE', s.get_path_name(), s.get_play_length(), s.get_editor_property('skeleton').get_path_name())
    print('NOTIFIES', [(str(e.notify_name), unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e), unreal.AnimationLibrary.get_anim_notify_event_duration(e)) for e in unreal.AnimationLibrary.get_animation_notify_events(s)])
