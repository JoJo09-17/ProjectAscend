import unreal
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
unreal.SystemLibrary.execute_console_command(world,'Automation RunTests Ascend.Combat.Saber.MovementRecovery+Ascend.Combat.Saber.MixedCombo+Ascend.Combat.Saber.FlyingBlade+Ascend.Combat.Saber.SkillSlots+Ascend.Combat.Saber.SpinSkill+Ascend.Combat.Melee.ContinuousSweep+Ascend.Combat.Player3C.InputCameraSprint+Ascend.Combat.Enemy.HitReaction+Ascend.Combat.ElementFX+Ascend.Combat.WeaponNiagara+Ascend.Combat.NinjaParameters')
