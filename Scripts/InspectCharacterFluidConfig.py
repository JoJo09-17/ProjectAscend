"""Read-only dump of the FluidNinja component defaults on the gameplay character blueprints."""
import json
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir())
OUT = ROOT / 'Saved' / 'FluidNinjaSystem'

FIELDS = [
    'SimulationMode', 'UsePAINTER_V2_ToTrackObjects', 'PV2_Connect_TrackpointsWithLines',
    'PV2_GenerateVelocity', 'PV2_Interpolation', 'EnablePainterDoubleBuffering', 'SimplePainterMode',
    'ContinuousInteractionWithOwnerActor', 'ContinuousInteractionInclusiveObjType',
    'ContinuousInteractionBoneNamesExact', 'ContinuousInteractionComponentNamesExact',
    'OverlapBasedInteraction', 'OverlapFilterInclusiveObjType',
    'TrackActorPrimitiveComponentsWithTag', 'TrackActorSkeletalMeshComponentsWithTag',
    'ForceTrackObjectsWithNocollisionFlag', 'UserInputBasedInteraction',
    'CameraFacingTraceMesh', 'TraceMeshMovingInWorldSpace', 'TraceMeshIsAlsoInteractionVolume',
    'ResolutionX', 'ResolutionY', 'SimPrecision', 'SimPrecisionIndex',
    'MaxSamplingFPS', 'MinSamplingFPS', 'HalfResPressureAndDivergenceBuffers',
    'PressureSolver1_MaxIterations', 'PressureSolver2_MaxIterations', 'UsePressureSolver1__DefaultIs2_',
    'Speed', 'BrushSize', 'BrushStrength', 'GlobalBrushScale', 'TraceMeshSizeCoeff',
    'ShowTraceMeshOnStandaloneOwner', 'TraceMeshInvisible', 'UseRenderTargetAsInput',
    'InputRenderTarget', 'InputMaterials', 'InputMaterialSelected', 'UseInputMaterials',
    'RGB_InputMaterial', 'DefaultPresetAsset', 'LoadedPresetAsset', 'EnableRayMarching',
    'PauseSimWhenNotVisible', 'LOD1_ReduceSimQuality', 'LOD2_ReduceSamplingFPS',
    'OutputMaterials', 'OutputMaterialSelected', 'FeedTaggedActorNiagaraComponent',
    'Make1stOutputAvailableForNiagara', 'MakePressureAvailableForNiagara',
]


def safe(fn, default=None):
    try:
        return fn()
    except Exception as exc:  # noqa: BLE001
        return f'<{type(exc).__name__}: {exc}>'


def describe(value):
    if isinstance(value, (str, int, float, bool)) or value is None:
        return value
    if hasattr(value, '__iter__'):
        try:
            return [describe(v) for v in value]
        except TypeError:
            pass
    return safe(lambda: value.get_path_name(), None) or safe(lambda: value.get_name(), None) or str(value)


def find_fluid_template(bp):
    """Locate the FluidNinja component template via the SubobjectData subsystem."""
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles = safe(lambda: list(subsystem.k2_gather_subobject_data_for_blueprint(bp)), [])
    if isinstance(handles, str):
        return handles
    for handle in handles:
        data = safe(lambda h=handle: subsystem.k2_find_subobject_data_from_handle(h))
        obj = safe(lambda d=data: unreal.SubobjectDataBlueprintFunctionLibrary.get_object(d))
        if isinstance(obj, str) or obj is None:
            continue
        cls_name = safe(lambda o=obj: o.get_class().get_name(), '')
        if 'FluidNinja' in str(cls_name) or 'Ninja' in str(cls_name):
            return obj
    return None


report = {}
for bp_path in ['/Game/Blueprints/BP_AscendPlayerCharacter', '/Game/Blueprints/BP_AscendFighter']:
    bp = unreal.load_asset(bp_path)
    if bp is None:
        report[bp_path] = 'blueprint load failed'
        continue
    component = find_fluid_template(bp)
    if isinstance(component, str) or component is None:
        report[bp_path] = {'error': f'fluid component template not found: {component}'}
        continue
    report[bp_path] = {
        'template_object': safe(lambda: component.get_name(), None),
        'template_class': safe(lambda: component.get_class().get_name(), None),
        'values': {
            field: describe(safe(lambda f=field: component.get_editor_property(f), '<missing>'))
            for field in FIELDS
        },
    }

(OUT / 'character_fluid_config.json').write_text(
    json.dumps(report, indent=1, ensure_ascii=False), encoding='utf-8')

for path, entry in report.items():
    print('===', path)
    if not isinstance(entry, dict) or 'values' not in entry:
        print('   ', entry)
        continue
    print('    template:', entry.get('template_object'), '/', entry.get('template_class'))
    for key, value in entry['values'].items():
        print(f'    {key} = {value}')
