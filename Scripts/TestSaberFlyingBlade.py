"""Run damage, sustained feedback, combo and cancellation regression tests."""
import unreal
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.SystemLibrary.execute_console_command(world,'Automation RunTests Ascend.Combat.Saber.FlyingBlade+Ascend.Combat.Saber.MixedCombo+Ascend.Combat.Melee.ContinuousSweep+Ascend.Combat.Feedback.Impulse+Ascend.Combat.Saber.SkillSlots+Ascend.Combat.Saber.Spin')
