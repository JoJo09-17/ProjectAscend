import unreal
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.SystemLibrary.execute_console_command(world,'Automation RunTests Ascend.Combat.ElementFX+Ascend.Combat.WeaponNiagara.Lifecycle+Ascend.Combat.NinjaParameter+Ascend.Combat.Saber.MixedCombo+Ascend.Combat.Melee.ContinuousSweep+Ascend.Combat.Saber.FlyingBlade+Ascend.Combat.Saber.SkillSlots+Ascend.Combat.Saber.SpinSkill')
