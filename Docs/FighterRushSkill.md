# Fighter 技能一：连续冲拳

使用 `/Game/ArtAsset/Animations/Fighter_Animations/Animation/Sequence/11_Combo_04` 的四个分段，重定向到项目 Manny。RT（键盘 R）触发；前两段自动衔接，进入 Seq3 后连续按 X 维持冲拳，停按则在当前拳伤害窗口结束后混合进入 Seq4。不会回到 Idle，也不会在技能段落间释放移动锁。

## 配置

`DA_Fighter_Manny → Fighter / Skills / Fighter Skill1` 引用 `/Game/Combat/Fighter/Skills/Rush/DA_Fighter_Rush`。

- **Stages**：四段 Montage、单次命中的 Damage / Damage Multiplier、Play Rate、Hit Feedback Scale。前两段的 Combo Transition Time 默认为 0.333 和 0.800 秒，保留源动画连续姿态。
- **Input Tag**：默认 `InputTag.Ability.Slot3`，对应现有 RT / R 映射；这是 Fighter 首个技能所使用的输入槽。其他职业沿用已有槽位行为。
- **Entry Grace Time**：进入第三段后建立连按节奏的宽限时间，默认 0.35 秒。
- **Required Presses**：默认 2 次独立按下，至少为 2。没有输入、只按一次或长按不会维持循环。技能前摇末尾的有效 X 输入可以带入第三段。
- **Max Press Gap**：持续输入的最大间隔，默认 0.35 秒，按游戏世界时间计算，与动画倍率独立。停按超过间隔就收招；不会积累一长串输入让角色失控地继续出拳。
- **Max Rush Duration**：默认 0，不限制持续连按时长；可设置技能最长冲拳时间。
- **Allow Dodge Cancel**：默认允许按移动方向闪避取消技能。**Can Interrupt Light Attack** 默认允许 RT 打断普通轻击，普通重击保持原有取消限制。
- **Rush Feedback**：逐拳的镜头位移/旋转、时长、频率及手柄电机强度，空挥也触发。命中反馈仍使用角色 CombatFeedback 与该段 Hit Feedback Scale。反馈不叠加，离开冲拳时停止仍属于技能的震动。

## 动画与伤害

专用 Montage 位于 `/Game/Combat/Fighter/Skills/Rush/Montages/AM_Manny_Fighter_Skill1_01` 至 `04`。第三段内部 `RushLoop` 为 0.4667–1.2667 秒，首尾姿态一致、root 不移动；只播放一次入场冲刺，持续连按时循环拳击段。

`MeleeCombat` 轨道的 **Ascend Fighter Skill Hit Window** 控制每拳伤害和冲拳反馈。每个窗口只伤害同一目标一次，下一个窗口允许再次命中；沿用双拳扫掠、遮挡与敌我判断。循环保留同一个 Montage 实例，旧实例通知有检查；退出、闪避、其他技能打断、失去控制、敌人受击或死亡均清除技能状态。

初始伤害为第 1 段 16，第 2 段每击 12，第 3 段每拳 3，第 4 段 30，均可在技能 DA 调整。技能中 X 只负责维持冲拳，不缓存普攻；Y 和重复 RT 不改写技能。自然收招后普通混合连招从第一段重新开始。

`Scripts/SetupFighterRushSkill.py` 创建资源并挂到 Fighter DA，保留普通轻重击及手动调节；`Scripts/VerifyFighterRushSkill.py` 检查资源、循环接缝、脚 IK 与 RT 映射。自动化入口：`Ascend.Combat.Fighter.RushSkill`。镜头与手柄输出接口可自动验证，实际震感、节奏与画面仍需实机体验。

2026-09-21：项目 Editor 模块编译通过。技能专用动画与运行时压缩采样统一为 240 Hz 后重同步脚部 IK，保持时长、姿态与 root 轨迹；源资源不变。帧间抽样的最大脚部 IK 偏差为 0.44 cm / 0.16°，循环接缝为 0 cm。`Saved/Logs/FighterRush240Tests.log` 中技能测试通过，包括无输入/单次输入、持续输入、停按、0.5/1/2.5 倍速循环、相同实例无重复入场位移、逐拳重复命中规则、反馈、闪避、外部打断、失去控制及敌人受击/死亡。全套回归中的另外 8 项通过，之前已有的 `Enemy.HitReaction` 材质基线断言仍失败（`Saved/Logs/FighterRushCombatTests.log`）；未修改对应材质。尚未进行人工 PIE 和实体手柄震感验收。

## 第三段持续索敌

RT / Ability Slot3 在起手时优先记录当前有效锁定敌人，否则选择前方范围内最近的可见敌人。Seq3 持续转向并通过 CharacterMovement 的动画 Root Motion 贴近目标；不叠加额外冲刺。连击期间保持同一目标，只有目标死亡、超出范围、被墙遮挡等失效时才重新选择。

在 `DA_Fighter_Rush → Targeting` 调整：

- **Enable Rush Tracking**：开关，仅影响第三段；关闭后使用原动画位移。
- **Rush Target Range**：650 cm，允许跟随和重新选敌的最大距离。
- **Rush Target Half Angle**：100°，自动选敌的半角；有效锁定目标不受锥形限制。
- **Rush Max Height Difference**：140 cm，避免追踪其他楼层的敌人。
- **Rush Contact Gap**：6 cm，双方胶囊表面之间的间距，自动适配目标胶囊大小。
- **Rush Follow Speed / Follow Sharpness**：1200 cm/s / 22，贴近速度上限和趋近强度。
- **Rush Turn Rate**：1080°/s，连续转向速度上限。转向和贴近随当前 Montage 播放倍率同步。

地面、胶囊碰撞、墙体/动态门遮挡和原双拳伤害 Notify 继续生效。切到第四段、闪避、被打断或死亡后停止跟随；没有延迟恢复定时器或残留追踪位移。配置脚本为 `Scripts/ConfigureFighterRushTracking.py`，只设置上述参数；动画、伤害和连按规则保持现有配置。

自动化入口：`Ascend.Combat.Fighter.RushTracking`，使用真实 Montage、移动组件和双拳伤害 Sweep，在 30/60/120 FPS 与 0.5/1/2.5 倍播放速度下攻击持续移动、播放受击动作的 Dummy。另检查保留目标、目标死亡换敌、墙体和动态门、高差、距离、贴近不越过目标和取消清理。

2026-09-21 索敌验证：编译通过。`FighterRushTrackingMovementTests.log` 的真实移动测试通过：30 FPS / 0.5x 命中 16 次，60 FPS / 1x 命中 35 次，120 FPS / 2.5x 命中 91 次（每组 2.5 秒）；稳定后的最大间距分别为 88.4 / 85.2 / 83.2 cm，目标停靠距离 82 cm。`FighterRushTrackingTests.log` 中 Fighter.Profile、Fighter.RushSkill、Melee.ContinuousSweep、Enemy.Dummy 回归通过；该日志的初版 Tracking 测试控制器缺少本地标记，修正测试后单测通过，运行时代码未因此改动。尚未进行人工 PIE 手感验收。
