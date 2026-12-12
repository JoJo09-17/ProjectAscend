# Saber 动画衔接（2026-09-27）

本轮针对普通攻击、移动起停、战斗姿态切换及技能进退场做调整。最终手柄手感仍需人工 PIE 确认，自动化通过不代表已完成视觉验收。

## 问题与修改

- Saber 的动画槽原先不持续更新底层姿态。现启用 `Always Update Source Pose`，让攻击/受击结束时衔接到正在更新的移动状态。
- 八段普攻 Montage 原先入场/退场均为 0.1 秒。现按段入场为 0.14、0.16、0.18、0.18 秒，退场为 0.20 秒、终结段为 0.24 秒，使用 Cubic 混合。
- 轻击原为全段 1.15 倍速，改为 1.0、1.0、0.95、0.95。重击原为 1.0、1.15、1.5、1.5，改为 1.0、1.0、1.05、1.0。
- 移动起停/姿态过渡片段使用 0.9 倍速、0.20 秒混合；探索/战斗姿态混合为 0.24 秒。移动输入速度不受这些参数影响。
- 两个 Saber BlendSpace 的样本权重插值速度由 12 调为 6，方向环绕与步幅校准保持原设置。
- Saber 自有六段技能 Montage 使用 0.14 秒入场、0.20 秒退场混合；技能段数、循环、通知、索敌及播放速度保持原设置。
- 普攻动画的 60 Hz 骨骼采样补密到 240 Hz 后重新同步足部 IK。原始关键帧的 root、pelvis、双脚及右手位置最大误差小于 0.00014 厘米。此采样率不等于游戏帧率，也不要求以 240 FPS 运行。

## 调参位置

打开 `/Game/Combat/Melee/Profiles/DA_Saber_Manny`：

- `Light Attacks / Heavy Attacks → Play Rate`：每段播放速度。
- `Locomotion → States → Locomotion Transition Blend Time`：起停及模式转换片段的混合时长。
- `Locomotion Transition Play Rate`：上述过渡片段的播放速度。
- `Combat Pose Blend Time`：探索与战斗姿态之间的混合时长。
- 每个 Montage 的 `Blend In / Blend Out`：单独控制该动作进退场。

`Scripts/TuneSaberTransitions.py` 会重新应用本轮调参值，不应在手工调整后无意重跑。`Scripts/RefineSaberComboIK.py` 补密并校验原始姿态；`Scripts/VerifySaberTransitions.py` 只读验证保存后的通知、速度与帧间 IK。

## 验证

项目 Development Editor 编译成功；7 项自动化通过：Saber Locomotion、MixedCombo、SpinSkill、SkillSlots，Melee ContinuousSweep，Archer Locomotion，Fighter RushSkill。涵盖提前输入、轻重混接、取消、移动锁、旧通知隔离和技能收尾。

8 段普攻共 750 个帧间采样点：压缩动画的脚部 IK 位置误差小于 0.42 厘米、角度误差小于 0.36 度。伤害及位移通知时间保持不变，播放速度变化仍由同一 Montage 时钟驱动。

日志和报告位于 `Saved/Logs/SaberTransitionTests.log`、`Saved/SaberTransitionTuning.json`、`Saved/SaberComboIKRefinement.json`、`Saved/SaberTransitionVerification.json`。IK 修改后的最终回归记录在 `Saved/Logs/SaberTransitionFinalTests.log`。
