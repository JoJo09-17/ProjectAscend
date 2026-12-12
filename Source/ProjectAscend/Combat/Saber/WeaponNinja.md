# Saber 火元素刀刃追踪

`DA_Saber_Manny` 的 `Weapon | Ninja` 开启 `Fire Weapon Ninja Trace` 后，选择火元素且正在普攻或施放近战技能时，将实际装备刀刃的采样点写入角色现有 Ninja 画布。待机、走路、攻击/技能结束、取消、受击、切换到其他元素、隐藏武器或死亡后停止写入；不额外扣除元素值、不改变伤害。已有火焰由模拟自然消散。

`/Game/Combat/Melee/Profiles/DA_Saber_Manny` 仅配置刀刃追踪开关和 12 个采样点。笔刷大小和强度每次采样均读取角色当前 Ninja 画布的 `BrushSize`、`BrushStrength`，大小换算与 Ninja Owner 输入一致：`BrushSize * TraceMeshSizeCoeff * 0.5`；后续全局缩放仍由 Ninja painter 处理。已移除 Saber 独立的半径和强度字段。火元素使用元素 DA 已配置的 `DA_Fluid_Character_Fire` 和 `MI_Fluid_Fire_002`；修改 DA 后需让画布重新加载预设才能反映到运行实例。

角色火焰风场隔离：`DisablePlayerCanvasWind.py` 将 `BP_AscendPlayerCharacter` 的 Ninja 组件 `Receive Wind Motors` 设为 false。角色自身画布（含刀刃火焰）忽略所有风场马达；挥刀追踪速度继续写入。玩家产生风场的组件仍正常工作，其他画布的风场接收设置保持原值。此开关作用于玩家整张画布，其他元素也不会接收风场马达。

`OnCollectExternalInputs` 在 Ninja 对齐相机、收集原有输入后且模拟前触发。武器使用与伤害盒相同的刀刃位置和方向；稳定的独立轨迹 ID 支持挥刀插值，瞬移或重新激活时换用新的 ID，避免跨落点连线。回调在角色结束时解除。

维护入口：`SetupSaberWeaponNinja.py` 保存配置；`VerifySaberWeaponNinjaPIE.py` 验证火元素待机禁写、攻击开启、火→水→火切换、笔刷尺寸同步及取消后归零。

`TuneCombatWind.py` 在玩家当前风场 DA 开启 `CombatOnly`，设置 `VelocitySmoothingRate=12`，将角色火焰 Ninja DA 的 `BrushSize` 设为 `0.24`。动作风场在普攻、技能或有效风场 Notify 期间采样；关闭及瞬移时清空速度历史，首次重新采样不产生跨帧脉冲。通用风场 DA 默认仍允许连续采样，避免改变其他角色的配置。

本次战斗启停改动：编译通过，Saber、元素画布切换及 DirectionalWind 共 7 项回归通过；PIE 确认待机 0 点、攻击 12 点、取消后 0 点，实际笔刷尺寸读取较小的角色 DA 值。视觉平滑程度仍需手柄实机确认。

2026-09-27：两个模块编译通过；`Ascend.Combat.Saber` 与 `Ascend.Combat.Elements.CanvasSwitch` 共 6 项回归通过。PIE 已确认火元素的 12 个点实际进入 Ninja painter，水元素归零，重新选择火后恢复。画面已观察到刀刃的红橙色轨迹。
