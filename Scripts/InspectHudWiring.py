import unreal
bp = unreal.load_asset('/Game/Blueprints/BP_AscendGameMode')
cdo = unreal.get_default_object(bp.generated_class())
for field in ('hud_class', 'default_pawn_class', 'player_controller_class'):
    try:
        print('{}={}'.format(field, cdo.get_editor_property(field)))
    except Exception as error:
        print('{} -> {}'.format(field, error))
print('ascend_hud_cdo_hud_class={}'.format(unreal.get_default_object(unreal.AscendHUD).get_editor_property('main_widget_class') if hasattr(unreal, 'AscendHUD') else 'no AscendHUD python type'))
