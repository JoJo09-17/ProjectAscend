# HellGirl 轻击收招

2026-10-08：按已确认方案，处理第三下及第四下停止连按后仍被移动锁拖住的问题。保留现有动作、六次按键对应的四段结构、原伤害与元素特效通知，以及末段接飞刀。

配置入口为 `/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl`。第三下 A 在 `LightAttacks[2]`，B/C 在 `LightThirdFollowUps[0/1]`，第四下在 `LightAttacks[3]`。展开各段的 Recovery：

- `MovementRecoveryTime`：Montage 时间，负数关闭移动收招。第三下 A/B/C 为 0.125 秒，第四下为 0.62 秒。实际不会早于最后伤害窗口或飞刀回收、既有连招衔接时点；播放速度改变时随 Montage 位置同步。
- `MovementRecoveryBlendTime`：退出收招时的实际淡出时间，第三下为 0.10 秒，第四下为 0.14 秒。
- `MovementRecoveryInputThreshold`：经过输入修饰器后的移动量阈值，默认 0.15，用于忽略摇杆噪声。

前两下及其他角色/重击/技能默认不启用。有效挥刀阶段仍锁移动；已缓存的下一次攻击优先于移动。没有移动输入就让动作自然结束。第三下 A/B/C 的自然淡出从 0.025 秒调到 0.10 秒，`BlendOutTriggerTime=0`，从短片尾开始淡出，避免提前覆盖伤害；混入时间与片段区间保持原样。第四下自然收招保持原设置。

移动意图在 CharacterMovement 约束加速度之前判定；手柄在攻击期间也提交意图，但不改变攻击朝向。退出时注销旧 Montage 的 Ability 回调，结束本次攻击并解锁，只禁用正在淡出的旧实例的 Root Motion。新攻击仍正常使用自己的 Root Motion。作为完成的攻击，保留原连招进度和第四下接重击的宽限；不是一次闪避取消。

`ConfigureHellGirlLightRecovery.py` 保存原配置与四个 Montage 到 `/Game/Combat/Saber/LightRecoveryBackup`，不覆盖已有备份。脚本不重建切片，逐项确认修改前后 Notify 完全一致；重新运行会恢复本轮指定参数，不要在独立调参后当作校验脚本运行。

验证脚本：`TestHellGirlLightRecovery.py`、`VerifyHellGirlLightRecoveryPIE.py`、`VerifySaberLightFourthHeavyPIE.py`。后者的快速连按路线同时持续提交移动，检查移动不能抢走缓存攻击。移动 PIE 分别覆盖第三下 A/B/C 和第四下的无输入/有输入收招，并通过 Enhanced Input 检查键盘、手柄移动动作。每个案例恢复同一出生位置，避免多次 Root Motion 累积移动到场景障碍旁影响测速。

第一轮实测第四下无移动输入约 2.11 秒结束，持续方向输入约 0.67 秒恢复移动（0.95 播放速率；采样时间受帧率影响）。自动化不能代替人工逐帧观感和实体手柄手感验收。

最终验证：Development Editor 编译成功，12 项自动化全部通过，涵盖新增 MovementRecovery、混合连招、飞刀、技能、伤害扫掠、受击、Player3C 和元素特效生命周期。`Saved/HellGirlLightRecoveryPIE.json` 的 11 个案例通过，其中键盘和手柄经 Enhanced Input 注入，实际产生移动；手柄闪避在第四下前摇打断攻击，伤害窗关闭，记录移动速度 1600 cm/s。`Saved/SaberLightFourthHeavyPIE.json` 的六条连招/停按/取消路线通过，其中提前连按同时持续输入移动。该旧分支脚本的直接 `PlayDodgeAnimation` 返回 false，不作为闪避动画验收依据；本轮另用真实手柄动作通路验证闪避取消与位移。
