"""Convert the two Trail_019 Cascade systems without replacing their originals."""
import json
from pathlib import Path
import traceback
import unreal
import CascadeToNiagaraConverter as converter
from RendererConverterInterface import RendererConverterInterface
import Paths

class AnimTrailRibbonConverter(RendererConverterInterface):
    @classmethod
    def get_input_cascade_module(cls):
        fx = unreal.FXConverterUtilitiesLibrary
        source = unreal.load_asset('/Game/TrailMaster/Particle/Trail/Trail_011-020/Trail_019/P_Trail_019')
        lod = fx.get_cascade_emitter_lod_level(fx.get_cascade_system_emitters(source)[0], 0)
        return type(fx.get_lod_level_type_data_module(lod))

    @classmethod
    def convert(cls, typedata, required, context):
        fx = unreal.FXConverterUtilitiesLibrary
        renderer = unreal.NiagaraRibbonRendererProperties()
        renderer.set_editor_property('material', fx.get_particle_module_required_per_renderer_props(required)[0])
        renderer.set_editor_property('facing_mode', unreal.NiagaraRibbonFacingMode.CUSTOM_SIDE_VECTOR)
        context.add_renderer('RibbonRenderer', renderer)
        context.set_local_space(False)
        context.set_parameter_directly('Particles.RibbonWidth', fx.create_script_input_float(50.), unreal.ScriptExecutionCategory.PARTICLE_SPAWN)
        context.set_parameter_directly('Particles.RibbonFacing', fx.create_script_input_linked_parameter('Engine.Owner.SystemXAxis', unreal.NiagaraScriptInputType.VEC3), unreal.ScriptExecutionCategory.PARTICLE_SPAWN)
        spawn = context.find_or_add_module_script('AnimTrailSampling', unreal.CreateScriptContextArgs(fx.create_asset_data(Paths.script_spawnrate)), unreal.ScriptExecutionCategory.EMITTER_UPDATE)
        assert spawn.set_parameter('SpawnRate', fx.create_script_input_float(120.))

ROOT = '/Game/TrailMaster/Particle/Trail/Trail_011-020/Trail_019'
report = {'assets': [], 'module_errors': []}
original_exit = converter.ConverterContextMgr.__exit__
original_import = converter.import_fx_converter_classes

def import_with_animtrail(directory, base):
    classes = original_import(directory, base)
    if base is RendererConverterInterface:
        classes.append(AnimTrailRibbonConverter)
    return classes

def record_exit(self, exc_type, exc_val, exc_tb):
    if exc_tb is not None:
        report['module_errors'].append(''.join(traceback.format_exception(exc_type, exc_val, exc_tb)))
    return original_exit(self, exc_type, exc_val, exc_tb)

converter.ConverterContextMgr.__exit__ = record_exit
converter.import_fx_converter_classes = import_with_animtrail
try:
    for name in ('P_Particle_019', 'P_Trail_019'):
        source = unreal.load_asset(ROOT + '/' + name)
        assert isinstance(source, unreal.ParticleSystem)
        destination = ROOT + '/' + name + '_Converted'
        if unreal.EditorAssetLibrary.does_asset_exist(destination):
            report['assets'].append(destination)
            continue
        result = unreal.ConvertCascadeToNiagaraResults()
        converter.convert_cascade_to_niagara(source, result)
        asset = unreal.load_asset(destination)
        assert isinstance(asset, unreal.NiagaraSystem)
        assert not result.cancelled_by_user and not result.cancelled_by_python_error
        assert unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
        report['assets'].append(asset.get_path_name())
finally:
    converter.ConverterContextMgr.__exit__ = original_exit
    converter.import_fx_converter_classes = original_import
    Path(unreal.Paths.project_saved_dir(), 'Trail019Conversion.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('TRAIL_CONVERSION', json.dumps(report))



