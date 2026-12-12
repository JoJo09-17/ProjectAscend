"""Tune only Fighter RT Seq3 target following; preserve animation/input/damage tuning."""
import unreal
skill=unreal.load_asset('/Game/Combat/Fighter/Skills/Rush/DA_Fighter_Rush')
assert skill
before=[(s.montage.get_path_name(),s.damage,s.damage_multiplier,s.play_rate,s.combo_transition_time,s.hit_feedback_scale) for s in skill.stages]
settings=dict(enable_rush_tracking=True,rush_target_range=650.0,rush_target_half_angle=100.0,
    rush_max_height_difference=140.0,rush_contact_gap=6.0,rush_follow_speed=1200.0,
    rush_follow_sharpness=22.0,rush_turn_rate=1080.0)
for name,value in settings.items(): skill.set_editor_property(name,value)
assert before==[(s.montage.get_path_name(),s.damage,s.damage_multiplier,s.play_rate,s.combo_transition_time,s.hit_feedback_scale) for s in skill.stages]
assert unreal.EditorAssetLibrary.save_loaded_asset(skill,only_if_is_dirty=False)
for name,value in settings.items(): assert skill.get_editor_property(name)==value,name
unreal.log('FIGHTER_RUSH_TRACKING_CONFIGURED')
