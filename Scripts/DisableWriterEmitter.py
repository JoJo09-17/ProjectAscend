"""逐个禁用带写模块的发射器，看 B 通道输出何时消失 —— 确定真正的写入者。

    python Scripts/DisableWriterEmitter.py

动作读 Saved/BonfireDisable.txt：<emitterName> | all-on
"""
from pathlib import Path

import unreal

SYSTEM = '/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace'
action = Path(unreal.Paths.project_saved_dir(), 'BonfireDisable.txt').read_text().strip()

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
world = editor.get_game_world()
report = {'action': action}
if not world:
    report['error'] = 'no pie world'
else:
    rigs = list(unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.AscendFluidWriterTestActor))
    if not rigs:
        report['error'] = 'no rig'
    else:
        component = rigs[0].get_component_by_class(unreal.NiagaraComponent)
        if action == 'all-on':
            for name in ('CompletelyEmpty', 'NE_ParticleCaptureBasic',
                         'VisualizedParticles', 'HiddenParticlesUsedAsNinjaInput'):
                component.set_emitter_enable(unreal.Name(name), True)
            report['set'] = 'all emitters on'
        elif action.startswith('only:'):
            # 只留一个发射器：其余全部禁用 —— 用来确定谁在写
            keep = action.split(':', 1)[1]
            for name in ('CompletelyEmpty', 'NE_ParticleCaptureBasic',
                         'VisualizedParticles', 'HiddenParticlesUsedAsNinjaInput'):
                component.set_emitter_enable(unreal.Name(name), name == keep)
            report['kept'] = keep
        else:
            # 按名字禁用：SetEmitterEnable 作用于该发射器的所有实例
            component.set_emitter_enable(unreal.Name(action), False)
            report['disabled'] = action

        # 顺便报告当前 RT 的 B 通道总量，用来判断写入是否消失
        rt = rigs[0].get_active_render_target()
        size = rt.get_editor_property('size_x')
        pixels = unreal.RenderingLibrary.read_render_target_raw_pixel_area(
            world, rt, 0, 0, size, size)
        if pixels:
            total = sum(abs(c.b) for c in pixels)
            nonzero = sum(1 for c in pixels if abs(c.b) > 1e-4)
            report['b_total'] = round(total, 2)
            report['b_coverage'] = round(nonzero / float(size * size), 4)

Path(unreal.Paths.project_saved_dir(), 'BonfireDisable.json').write_text(
    __import__('json').dumps(report, indent=2))
unreal.log('BONFIRE_DISABLE ' + __import__('json').dumps(report))
