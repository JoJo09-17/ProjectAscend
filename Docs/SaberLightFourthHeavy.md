# 轻击第四段后的重击分支

Saber 播放到轻击逻辑第四段后，重击接入 Katana Sequence2 / Version 01 / Combo Attack 04 的四个分段动画。每段消耗一次重击输入；提前输入缓存一条，窗口打开后覆盖 Montage。停按时只完成当前段并收招，不自动播放剩余段。

第三轻击原有的两次额外按键保持不变，因此完整输入是轻、轻、轻（三段的第一小段）、轻（三段的第二小段）、轻（三段的第三小段）、轻（第四段），随后重、重、重、重。任意路线到达轻击第四段都可进入此分支，符合已有的混合连招规则。

新配置位于 `UAscendMeleeProfile.LightFourthHeavyFollowUps`，已写入 `DA_Saber_Manny` 与 `DA_Saber_HellGirl`。空数组保留旧行为。最后一段轻击启用 `PrioritizeLightFourthHeavyFollowUp`：该段内多按轻击不会提前绕回起手，也不会覆盖已缓存的重击。重击在前摇可缓存、窗口内立即衔接，收招后还有 `LightFourthHeavyInputGrace=1.2` 秒容错；由 `ConfigureSaberHeavyPriority.py` 配置。

分支中按轻击回轻击第一段；分支结束后再按重击回普通重击第一段。第四轻击自然完成后，主动重新按轻击仍会开始新一轮轻击，清除旧分支机会。分支内部的自然结束衔接沿用 `MeleeComboResetDelay`；超时、闪避取消、受击、死亡和技能替换均清除分支进度。

资源及调节入口：

- Manny 序列：`/Game/Combat/Melee/Manny/KatanaCombo04/Manny_Saber_AS_Combo_Attack_04_01..04_Seq`。
- Manny Montage：`/Game/Combat/Melee/Montages/AM_Manny_Saber_LightFourthHeavy_04_01..04`。
- HellGirl：`/Game/ArtAsset/Character/HellGirl/Gameplay/Animations` 下对应 `HellGirl_` 前缀资源。
- 每段伤害、倍率、播放速度、反馈缩放在新 DA 数组中独立调节。初始数值参照现有普通重击，不附带普通重击第四段的闪身。
- 前三段使用源动画 `Katana_weapon_01` 骨骼的飞出、旋转与接回轨迹；飞刀窗口依次为 0.066667–1.12、0.233333–1.32、0.316667–1.34 秒。第四段保持持刀伤害窗口 0.23–0.42 秒。连招窗口至少等到接刀时点，因此提前缓存不会截掉飞刀和接刀。
- Root Motion 保留，双脚 IK 加密至 240 Hz 后同步，并同步手部 IK。两个骨架各 41 个采样时点通过验证，最大脚 IK 位置误差 0.353 cm、旋转误差 0.143°。

维护顺序：`SetupSaberLightFourthHeavy.py` 生成资源及轨迹记录，`ConfigureSaberLightFourthHeavy.py` 写入初始窗口与 DA，`VerifySaberLightFourthHeavy.py` 校验资产。配置脚本会重置新分支的调参值，只应在首次配置或明确需要恢复默认值时执行。

`SetupSaberFlyingBlade.py` 在基础资源生成后烘焙并绑定三份飞刀 DA：`/Game/Combat/Saber/FlyingBlade/DA_Saber_FlyingBlade_04_01..03`。使用 120 Hz 手部相对轨迹，校正接刀握柄后驱动同一把可见武器，伤害盒随飞刀扫掠。出手/接刀各 0.04 秒混合到普通持刀姿态。轨迹和每目标伤害间隔均按 Montage 时间推进，随攻击速度同步。

初始持续伤害间隔为 0.1 动画秒；每次伤害为该段伤害及角色攻击属性贡献的 20%。每个敌人独立计时，重复扫掠命中不会在同一间隔内叠加；第四段使用普通持刀伤害。世界遮挡阻止穿墙伤害。离开飞刀接触范围不会继续挂持续掉血效果。

`ContactFeedback` 可调持续震屏幅度、频率、手柄强度和马达通道。持续接触反馈拥有独立镜头实例及手柄句柄，在保持接触且已确认造成伤害后开启，期间不反复重启噪声相位。离开敌人、接刀、取消、受击、死亡和技能替换均停止反馈并复位武器；空挥不震。实际手柄马达效果仍需连接设备体验。

`TestSaberLightFourthHeavy.py` 运行混合连招、连续扫掠、技能槽和旋转技能回归；`VerifySaberLightFourthHeavyPIE.py` 在实际关卡中测试提前连按、窗口内输入、停在轻击第四段、停在分支第一/第三段以及取消。PIE 脚本不替代手动操作的衔接姿态、命中反馈和方向闪避手感验收。

2026-09-28：Development Editor 编译成功；四项 C++ 自动化回归通过；重启后八段资产校验通过；HellGirl 在 DevelopmentMap 的六项 PIE 脚本检查通过，记录在 `Saved/SaberLightFourthHeavyPIE.json`。PIE 检查确认取消后不会残留重击缓存；该角色调用方向闪避动画返回 false，因此未将其记为方向闪避动画或手动手感验收。C++ 覆盖了玩家/敌人攻击移动锁、闪避打断、技能替换、受击和死亡的状态清理。

回归期间还修复了 `CancelAttack` 在测试世界已回收时访问空世界计时器的崩溃，并加入无世界组件清理检查；修复后重新运行自动化和 PIE 均完成。

飞刀与末段优先衔接追加验证：`VerifySaberFlyingBladePIE.py` 在真实 HellGirl PIE 中用两名临时靶子持续跟随飞刀，首段共造成 22 次伤害（每靶 11 次），第二段空挥伤害/持续反馈均为零，第三段造成 4 次伤害后取消，确认后续不再扣血或震动。三段实测最大刀手距离约 478 / 550 / 428 cm，持续接触期间手柄句柄保持不变；此测试验证逻辑，靶子移动属于测试夹具，不代表静止敌人每次必吃全部伤害。记录在 `Saved/SaberFlyingBladePIE.json`。

更新后的六项连招 PIE 检查全部通过，额外覆盖末段重复五次轻击仍保持第四段、缓存重击后再按轻击仍进入指定飞刀分支。最后一击收招后的 1.2 秒容错由 C++ 混合连招测试覆盖。手动姿态观感及实体手柄震动强度仍需体验验收。

最终 Development Editor 编译通过，重启后 `TestSaberFlyingBlade.py` 的六项 C++ 回归全部成功：Impulse、ContinuousSweep、FlyingBlade、MixedCombo、SkillSlots、SpinSkill。通用连续扫掠测试使用关闭末段优先开关的临时配置验证循环路线；Saber 专项测试使用真实配置验证末段轻转重规则。编辑器后台帧率选项已恢复，项目编辑器保持打开。

飞刀轨迹修正：初版错误地共用源骨架的手部相对轨迹，HellGirl 手骨坐标轴不同，导致飞行方向被旋转。`RebakeSaberFlyingBladeFrames.py` 改为在 root 空间保留源武器路径，校准出手与接刀位置，然后反算各目标骨架的手部相对变换；握柄位置校正不再随刀旋转而绕圈。Manny 使用原飞刀 DA，HellGirl 使用 `_HellGirl` 后缀的独立三份 DA。此脚本只改轨迹和绑定，保留伤害与反馈调参；初始配置脚本也会执行该转换。原有“飞出距离、伤害正确”测试不足以验证飞行方向，现追加 root 空间重建和实际 PIE 手骨坐标检查。

修正后重新打开编辑器，资产校验与飞刀 PIE 检查通过；三段已测区间的实际 root 轨迹位置误差分别不超过 0.077 / 0.102 / 0.041 cm，首段两靶共 20 次伤害、第二段空挥零伤害零反馈、第三段 4 次伤害后取消并停止后续伤害和反馈。第三段完整后半段由离线烘焙重建覆盖，PIE 有意提前取消。首次启动 PIE 曾在 Python 插件垃圾回收中崩溃，重启后未复现；修正资产在崩溃前已保存。截图只能辅助检查单帧，动态观感仍需手动体验。

飞刀击退：每次确认扣血后对存活敌人刷新一次水平向外推力，回收段也不会把敌人拉向玩家。DA 的 `KnockbackSpeed=220 cm/s`、`KnockbackDuration=0.15 s` 控制初始速度及线性衰减，单次无遮挡总位移约 16.5 cm；连续命中只刷新、不叠加速度。用 CharacterMovement 的逐帧碰撞扫掠执行，避免受击 Root Motion 抵消击退，不附加挑飞。阻挡、目标死亡、接刀、技能替换和取消会清理推力；伤害为零或未实际扣血不启动推力。`ConfigureSaberFlyingBladeKnockback.py` 可单独配置六份飞刀 DA。

击退验证：Development Editor 编译与六项 C++ 战斗回归通过，新增断言覆盖水平向外移动、重复碰撞不叠加速度、无扣血不刷新、墙体阻挡及取消清理。PIE 临时靶子启用移动，命中后检测到逐帧向外位移（最大约 4.32 / 3.46 cm），空挥仍无伤害和反馈，取消停止后续伤害；飞刀 root 轨迹误差仍小于 0.1 cm。该测试使用跟随飞刀的靶子保证持续接触，不代表固定敌人承受的总击退距离。实际连续受击的手感仍需试玩。
