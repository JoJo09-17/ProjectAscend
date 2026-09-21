# Saber 移动动画

剑士使用 Sword_Animations 包的 Sequence2 普通与战斗版本：Idle、Walk、Run，以及对应 Combat 动作。已通过 RTG_Sword_Manny 重定向到项目 Manny。

资源位于 `/Game/Combat/Melee/Locomotion`：

- `ABP_Saber_Manny`：专用动画蓝图，保留 Manny 的跳跃、下落、落地、脚部 IK，以及 MeleeSlot、RangedSlot、HitReactionSlot。
- `BS_Saber_WalkRun`：速度 × 相对角色朝向的移动方向，支持前进、斜向、侧移和后退。速度参考点为 0、200、600 cm/s；方向 -180° 到 180°，边界使用相同后退动画并允许循环输入。
- `BS_Saber_RelaxedWalkRun`：普通持剑待机和八方向移动，速度/方向参数与战斗版本相同，步频按普通 Root Motion 版本校准。
- `Manny/Saber_*`：重定向后的持剑待机和移动序列。

`DA_Saber_Manny` 的 Locomotion → LocomotionAnimClass 指向 ABP_Saber_Manny。角色生成时按 DA 应用，因此 Saber 主角和敌人共用此配置。Archer 的动画蓝图保持原配置。修改 DA 后重新进入 PIE 生效。

普通/战斗姿态在 Idle 与 Walk / Run 状态内平滑混合，两套移动播放器使用 SaberGait 同步组。攻击、闪避或受击 Montage 活动时进入战斗姿态，并刷新 CombatPoseDuration（默认 5 秒）；时间到后回到普通姿态。AlwaysCombatPose 可保持战斗姿态；蓝图取得 UAscendSaberAnimInstance 后调用 SetCombatPose(true) 可在锁定目标时保持，调用 false 恢复自动超时。

Locomotion → States 下的 RelaxedMovement 与 CombatMovement 各配置 WalkStart、WalkStop、RunStart、RunStop。每个数组有 9 项，顺序为后、后左、左、前左、前、前右、右、后右、后；最后一项与第一项共用，以覆盖 ±180°。IdleToCombat / CombatToIdle、WalkToCombat / CombatToWalk、RunToCombat / CombatToRun 配置六个姿态过渡。

起步、停步和姿态过渡通过独立 SaberLocomotionGroup / SaberLocomotionSlot 播放，位于主状态机之后、现有技能 Slot 之前。它们不锁移动，也不延迟攻击；重新移动可立即覆盖停步，反向移动、空中状态、攻击、闪避、受击和死亡会结束当前移动过渡。专用姿态过渡是前向动作，侧移时使用姿态混合。WalkRunThreshold（默认 350 cm/s）决定步态选择；LocomotionTransitionBlendTime（默认 0.12 秒）控制这些过渡 Montage 的混合时间。Idle 与移动播放器的普通/战斗混合时间可在动画蓝图的 Blend Poses by bool 节点调整。

两组 Movement 的 JumpStart / JumpLoop / JumpEnd 配置普通与战斗起跳、空中和落地。起跳后保持该组动作至落地动画结束，避免超时导致空中或落地姿态突然换组。落地使用完整剑士姿态，已移除原 Manny 的叠加落地接法。跳跃位移仍由 CharacterMovement 控制。

停步使用实际水平速度判断，减速期间继续移动姿态，速度降至 3 cm/s 以下才转入待机。静止保留最后移动方向，避免输入松开时方向突然回正。BlendSpace 速度输入平滑时间为 0.06 秒，样本权重速度为 12；可在 BlendSpace 编辑器中调整。更换动画或调节各方向步频，可编辑样本的 Animation 和 Rate Scale。

移动循环关闭 Root Motion 并锁定首帧根骨骼，由 CharacterMovement 驱动胶囊位移。步频已按包内对应 Root Motion 版本的实际移动速度校准；攻击 Montage 的 Root Motion、攻速和连招窗口继续使用现有逻辑。

当前角色最大速度为 600 cm/s，键盘全速移动使用跑步，手柄低幅输入经过走路区间。需要降低移动速度可调角色 CharacterMovement 的 MaxWalkSpeed，同时调整 BlendSpace 的速度样本和步频以减少滑步。

`SetupSaberLocomotion.py` 为生成脚本，`CalibrateSaberLocomotion.py` 校准步频；手动调整后不要重跑覆盖配置。

重定向后的移动序列必须同步 `ik_foot_l/r` 与 `foot_l/r` 的组件空间轨迹，否则 Manny 的脚部 IK 会把运动中的脚拉回静态目标。生成脚本已加入同步步骤；`FixSaberFootIK.py` 可单独修复现有移动序列，不覆盖 BlendSpace 和步频配置。`VerifySaberLocomotion.py` 检查 17 个序列的多个时点，要求脚与 IK 目标的位置误差小于 1 cm、旋转误差小于 2°。

`SetupSaberStates.py` 生成与配置普通移动、两套起停、六个姿态过渡和两套跳跃；手动修改配置后不要重跑覆盖。`VerifySaberStates.py` 检查这批 93 个序列的九个时点；2026-09-15 检查通过，最大脚/IK 位置误差 0.455 cm、旋转误差 0.543°。报告：`Saved/SaberStatesVerification.json`。

2026-09-15：Editor 模块与动画蓝图编译通过，三项 `Ascend.Combat` 回归通过。新增覆盖持有/释放战斗姿态、方向起步和停步、停步时立即重新移动、起步中攻击、空中超时与落地保持同组动作。日志：`Saved/Logs/SaberStatesCombatTests.log`。自动检查已完成，PIE 中的视觉与手感仍需实机确认。

2026-09-14：项目 Editor 模块编译通过；17 个重定向序列的骨架、根骨骼锁定与多时点身体姿态检查通过；`Ascend.Combat` 三项回归通过，包括 Saber 生成时应用动画类、27 个速度/方向样本及权重、侧移方向、减速/停步状态、资源武器、四段连招和敌人受击。日志：`Saved/Logs/SaberLocomotionCombatTests.log`。实际 3C 手感和视觉过渡仍需在 PIE 中确认。
