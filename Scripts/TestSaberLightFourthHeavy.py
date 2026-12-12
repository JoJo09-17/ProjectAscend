"""Run branch integration and shared melee/cancellation regression coverage."""
import unreal
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.SystemLibrary.execute_console_command(world, 'Automation RunTests Ascend.Combat.Saber.MixedCombo+Ascend.Combat.Melee.ContinuousSweep+Ascend.Combat.Saber.SkillSlots+Ascend.Combat.Saber.Spin')
