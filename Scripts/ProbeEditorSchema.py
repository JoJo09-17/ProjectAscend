"""Report which schema the connected editor has actually loaded (duplicate-editor triage)."""
import os
import unreal

print('editor_pid={}'.format(os.getpid()))

prof = [n for n in dir(unreal.AscendMeleeProfile) if 'agnet' in n or 'odge' in n]
print('profile_members={}'.format(sorted(prof)))
attack = sorted(n for n in dir(unreal.AscendMeleeAttack) if not n.startswith('_'))
print('attack_members={}'.format(attack))
print('feedback_scale_on_attack={}'.format('hit_feedback_scale' in attack))
print('style_enum={}'.format([n for n in dir(unreal.AscendCombatProfileStyle) if not n.startswith('_')]))

dll = os.path.join(unreal.Paths.project_dir(), 'Binaries', 'Win64')
print('dlls={}'.format(sorted(
    (f, round(os.path.getmtime(os.path.join(dll, f)))) for f in os.listdir(dll) if 'ProjectAscend' in f)))
