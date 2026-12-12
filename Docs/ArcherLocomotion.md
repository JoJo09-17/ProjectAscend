# Archer 移动状态

弓手的起步、急停姿势可以直接接拉弓。摇杆反向时保留移动状态，朝向按照角色移动组件的 Rotation Rate 过渡。蓄力循环为 1.6 秒，松手、闪避取消和出箭仍使用各自的输入与通知窗口。AzureDemonGirl 的起停混合、闪避混合和松弦 Montage 参数在 `Scripts/SetupArcherTransitions.py` 中配置。

玩家弓手 AzureDemonGirl 的地面闪避使用原包 `06_Dodge/02_Dodge_Combat` 的八向持弓动作。推住方向按手柄 B，按起步时的朝向选择前、后、左右或斜向动作。动画已转为原地，胶囊由闪避位移驱动。速度、位移时长、动画速率和方向槽均在 `DA_Archer_AzureDemonGirl → Dodge` 中调整。

闪避位移完成后，松杆使用原动作的落地收势，播放速度逐步过渡到 `RecoveryPlayRate`。有移动输入时，`MoveRecovery` 按相同方向索引接入 `06_Dodge_Combat_to_Run` 的后半段，接跑和冲刺共用这一落脚动作。松杆会淡出接跑姿势，拉弓可以接管已结束位移的收招。

Archer 使用购买资源包 `/Game/ArtAsset/Animations/Archer/Animation/Sequence` 的普通与战斗动作，通过现有 `RTG_Archer_Manny` 重定向到项目 Manny。资源位于 `/Game/Combat/Ranged/Locomotion`。

- `ABP_Archer_Manny`：独立弓箭手动画蓝图，保留射箭、近战、受击 Slot 与脚部 IK。
- `BS_Archer_RelaxedWalkRun`：普通持弓 Idle 和八方向 Walk / Run。
- `BS_Archer_CombatWalkRun`：战斗持弓 Idle 和八方向 Walk / Run。
- `Manny/Archer_AS_*`：两套待机、移动循环、起停、跳跃和六个普通/战斗姿态过渡，共 110 个序列。

`DA_Archer_Manny → Locomotion → LocomotionAnimClass` 指向 `ABP_Archer_Manny`。使用该 DA 的主角和远程敌人在生成时自动应用动画类。当前主角职业由其原有 BP / DA 配置决定；本次配置移动状态不会切换主角职业。

`Locomotion → States` 管理 RelaxedMovement / CombatMovement 及六个姿态过渡。每个起步/停步数组有九项，顺序为后、后左、左、前左、前、前右、右、后右、后；末项与首项共用，覆盖 ±180°。JumpStart / JumpLoop / JumpEnd 分别配置起跳、空中与落地。脚部 IK 目标已同步到脚的动画轨迹；落地使用完整弓箭手姿态，移除了原 Manny 的叠加落地接法。

普通和战斗移动以速度 0 / 200 / 600 cm/s、方向 -180° 至 180° 混合，方向允许循环。两套移动使用 ArcherGait 同步组，样本步频按原资源中的位移速度校准。可在 BlendSpace 中调整样本 Animation、Rate Scale 和速度参考点。

源资源的水平移动写在 pelvis 中，单独锁 root 会使模型在胶囊内向前漂移、循环时跳回起点。地面移动序列已先转换为原地动画，再同步脚部 IK；循环移除匀速前进轨迹并保留身体周期摆动，起停和姿态过渡移除完整水平位移，角色实际移动由 CharacterMovement 控制。`FixArcherLocomotionDrift.py` 可修复现有生成序列，生成脚本也已加入转换步骤；不会重新生成射箭 Montage。

射箭、闪避和受击进入战斗姿态，最后一次战斗动作后默认保持五秒。CombatPoseDuration 调整持续时间；AlwaysCombatPose 保持战斗姿态。锁定目标等蓝图逻辑可在 Archer 动画实例上调用 SetCombatPose(true)，释放时调用 false 恢复自动超时。空中与落地保持起跳时的动作组，避免超时导致姿态突然换组。

起停和姿态过渡使用独立 ArcherLocomotionGroup / ArcherLocomotionSlot，放在主状态机之后、技能 Slot 之前。过渡不会锁移动；重新移动立即覆盖停步，反向移动、起跳、攻击、闪避、受击和死亡可结束移动过渡。六个专用姿态过渡为前向动作，侧移使用普通/战斗姿态混合。WalkRunThreshold 默认 350 cm/s，LocomotionTransitionBlendTime 默认 0.12 秒；普通/战斗循环的姿态混合时间在动画蓝图的 Blend Poses by bool 节点调整。

`SetupArcherStates.py` 生成并配置资产，手动修改后不要重跑覆盖。`VerifyArcherStates.py` 检查全部序列九个时点的脚部 IK、DA 资源和现有射箭配置。

普攻第三段已试配为后撤：`DA_Archer_Manny → Archer / Combo / Ranged Light Stages` 下标 2 指向 `AM_Manny_Archer_Combo_05_03_Backward`。其序列 `Manny_Archer_AS_Combo_Attack_05_03_Backward_Seq` 只反转水平 root 位移，保留原动作姿态、朝向、垂直运动、时长、Notify 和混合配置；原版动画和 Montage 保留。恢复前移时将第三项改回 `AM_Manny_Archer_Combo_05_03`。`SetupArcherBackwardAttack.py` 可重复配置，不会再次反转已生成的序列；重新运行完整 `SetupArcherAnimations.py` 会恢复原始攻击配置。

2026-09-15：Editor 模块和动画蓝图编译通过；110 个序列检查通过，脚部 IK 最大位置误差 0.672 cm、旋转误差 0.374°。四项 `Ascend.Combat` 回归通过；新增覆盖 Archer 生成时应用动画类、两套 27 样本 BlendSpace、起停覆盖、四段射箭连招、攻速、攻击移动锁、普通攻击闪避取消、重击取消规则、空中与落地姿态保持，同时验证原有 Saber、近战碰撞和敌人受击。报告 `Saved/ArcherStatesVerification.json`，日志 `Saved/Logs/ArcherStatesCombatTests.log`。PIE 视觉表现与手感仍需实机确认。
