"""Recompile the wind Niagara preset and fail on a module compile error."""
import re
import unreal

module = unreal.load_asset('/Game/Combat/Wind/Modules/NM_ApplyWindField')
system = unreal.load_asset('/Game/Combat/Wind/FX/NS_WindSwirlDust')
assert module and system
graph = '\n'.join(unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(module))
for required in ('User.WindField', 'GetWindBounds', 'SampleWindWorld',
                 'Particles.Velocity', 'Transient.PhysicsForce'):
    assert required in graph, required
assert any(f'in {pin} <- NiagaraNodeParameterMapGet.Particles.Position' in graph
           for pin in ('InPosition', 'Position')), 'Particle position is not connected'
system_graph = '\n'.join(unreal.AscendEnergyEditorLibrary.describe_niagara_script_graph(system))
assert "NiagaraNodeFunctionCall 'NM_ApplyWindField'" in system_graph
print('WIND_USER_PARAM', unreal.AscendEnergyEditorLibrary.has_niagara_user_parameter(system, 'User.WindField'))
report = unreal.AscendWindNiagaraEditorLibrary.compile_wind_system(system)
for line in report:
    print('WIND_COMPILE', line)
assert report
assert not any('error=' in line and not line.endswith('error=') for line in report), 'Wind preset compile error'
assert all('status=3' in line for line in report), report
shader = unreal.AscendEnergyEditorLibrary.get_niagara_gpu_shader_text(system)
print('WIND_GPU_SHADER', 'SampleWindWorld' in shader, 'ApplyWindField' in shader, len(shader))
assert 'SampleWindWorld' in shader and 'ApplyWindField' in shader
# Inspect the executable module body, not only the graph links. A stale function
# version can keep a visible link while compiling the sample position to zero.
bodies = re.findall(r'void NM_ApplyWindField\w*\([^;{}]*\)\s*\{([^}]+)\}', shader)
assert bodies and all('Context.MapUpdate.Particles.Position' in body for body in bodies), \
    'Wind sampling no longer reads the live particle position'
