"""Author the enemy hit-reaction MaterialController asset.

Idempotent: creates /Game/Materials/DA_HitReact_Enemy once and leaves hand edits alone on
later runs unless RESET is set.
"""
import unreal

PATH = '/Game/Materials'
NAME = 'DA_HitReact_Enemy'
RESET = False

existing = unreal.EditorAssetLibrary.does_asset_exist(f'{PATH}/{NAME}')
if existing and not RESET:
    print('keeping existing', f'{PATH}/{NAME}')
    asset = unreal.load_asset(f'{PATH}/{NAME}')
else:
    asset = unreal.load_asset(f'{PATH}/{NAME}') if existing else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        NAME, PATH, unreal.AscendMaterialController, unreal.DataAssetFactory())
    assert asset, 'could not create the hit reaction asset'

    def linear_curve(start, end, span):
        curve = unreal.RuntimeFloatCurve()
        text = ('(EditorCurveData=(Keys='
                f'((Time=0.000000,Value={start:.6f},InterpMode=RCIM_Linear),'
                f'(Time={span:.6f},Value={end:.6f},InterpMode=RCIM_Linear)))'
                ',ExternalCurve=None)')
        assert curve.import_text(text), 'curve authoring failed'
        return curve

    # A short punchy flash: full brightness on impact, gone by the end of the duration.
    DURATION = 0.3
    asset.set_editor_property('duration', DURATION)
    asset.set_editor_property('playback', unreal.AscendMaterialPlayback.ONCE)
    rim = asset.get_editor_property('rim')
    rim.set_editor_property('enabled', True)

    color = rim.get_editor_property('rim_color')
    color.set_editor_property('use_curve', True)
    color.set_editor_property('value', unreal.LinearColor(1.0, 0.35, 0.25, 1.0))
    color.set_editor_property('life_curve', linear_curve(1.0, 0.0, DURATION))
    rim.set_editor_property('rim_color', color)

    exponent = rim.get_editor_property('rim_exponent_in')
    exponent.set_editor_property('use_curve', False)
    exponent.set_editor_property('value', 3.0)
    rim.set_editor_property('rim_exponent_in', exponent)

    intensity = rim.get_editor_property('rim_intensity')
    intensity.set_editor_property('use_curve', True)
    intensity.set_editor_property('value', 6.0)
    intensity.set_editor_property('life_curve', linear_curve(6.0, 0.0, DURATION))
    rim.set_editor_property('rim_intensity', intensity)

    asset.set_editor_property('rim', rim)
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset), 'save failed'
    print('authored', f'{PATH}/{NAME}')

print('duration', asset.get_editor_property('duration'), 'playback', asset.get_editor_property('playback'))
print('HIT_REACT_ASSET_DONE')
