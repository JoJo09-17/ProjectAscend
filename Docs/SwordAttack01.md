# Saber Attack01

`DA_Saber_Manny` 的 LightAttacks 已替换为新 Sword_Animations 资源的 Attack01 四段连招。使用包内 Sequence2（Manny）版本，经 `RTG_Sword_Manny` 重定向到项目 Manny 骨架。

重定向序列位于 `/Game/Combat/Melee/Manny/SwordAttack01`。Montage 位于 `/Game/Combat/Melee/Montages`，名称为 `AM_Manny_Saber_Combo_01_01` 到 `AM_Manny_Saber_Combo_01_04`。

调整攻击动画：打开 `/Game/Combat/Melee/Profiles/DA_Saber_Manny`，修改 LightAttacks 各段的 Montage。原有伤害、伤害倍率和播放倍率保留；新增第四段沿用原最后一段的伤害参数。重击和 Archer 配置保留。

每段 Montage 的 MeleeCombat 轨道上有一个 `Ascend Melee Hit Window`，它同时控制刀光和刀刃碰撞盒：第一段 0.10–0.37 秒、第二段 0.13–0.61 秒、第三段 0.10–0.32 秒、第四段 0.17–0.57 秒。拖动通知区间即可细调。所有动画均启用 Root Motion，允许攻击时产生动画自带的位移，移动输入仍锁定。

当前角色或敌人引用 `DA_Saber_Manny` 时，会使用这组新动画。正在打开的编辑器若缓存了旧 DA，请停止 PIE 后对该 DA 执行资产重载，或重启编辑器再测试。

`SetupSwordAttack01.py` 用于首次生成/重新绑定，不要在手动调好 Notify 时点后重跑，它会重设通知窗口。`VerifySwordAttack01.py` 检查四段绑定、骨架、Slot、通知、姿态和动画位移。

连续攻击从前摇开始缓存一次输入，重复按键刷新缓存有效期。前摇中按下的输入会一直保留到本段衔接窗口开启，因此放缓攻速、时间膨胀或更长前摇都不会丢掉这次输入；`MeleeInputBufferDuration` 从窗口开启时刻起算，而不是从按下时刻。在最后一个伤害窗口结束后，下一次战斗更新直接混合进入下一段，不必等完整 Montage 播完。Attack01 默认衔接时点为 0.37、0.61、0.32、0.57 秒（原动画时间，随攻速同步缩放），沿用 Montage 的 0.1 秒混合。

在 DA 的 Combo 分类配置 `MeleeInputBufferDuration`（默认 0.65 秒）和 `MeleeComboResetDelay`（默认 0.8 秒）。各段 LightAttacks 的 `ComboTransitionTime` 默认 -1，自动取最后一个伤害 Notify 的结束时点；填入非负秒数可延后衔接，实际取值会被夹在 0 到 Montage 长度之间，避免配出永不开启的窗口。为了保证挥击实际命中，不会提前跳过尚未完成的伤害窗口。闪避/受击/死亡取消后不会再执行缓存攻击；外部 Montage（死亡、技能、另一次挥击）打断当前挥击时，能力任务以 interrupted 而非 cancelled 结束，因此打断同样会清空缓存输入、连招进度和伤害窗口，不会在打断后自动补一刀。

调试连招窗口：控制台 `ascend.Melee.ComboDebug 1` 会打印每次缓存（按下时刻、窗口开启时刻、失效时刻）、推进（段号、Montage 位置、衔接时点）和丢弃（过期输入），便于在 PIE 里对着实际窗口调手感。

2026-09-18：修正连招窗口的两处手感问题。一是缓冲计时改为从本段衔接窗口开启时刻起算，前摇中按下的输入不再因为攻速低于 1 或前摇长于 `MeleeInputBufferDuration` 而被丢弃；二是外部 Montage 打断当前挥击时按取消处理，清空缓存输入、连招进度与伤害窗口。Editor 模块编译通过，`Ascend.Combat` 四项回归通过（含慢段前摇输入保留、窗口开启后衔接、过期输入不续招、外部打断清理与移动锁释放）。日志：`Saved/Logs/MeleeComboWindows.log`，逐帧窗口决策：`Saved/Logs/MeleeComboDebugTrace.log`。PIE 实机手感仍需确认。

2026-09-14：项目 Editor 模块编译通过，`Ascend.Combat.Melee.ContinuousSweep` 和 `Ascend.Combat.Enemy.HitReaction` 回归通过。连招回归使用真实 Manny Montage 与近战技能，检查四段提前输入、恢复期覆盖、单次缓存消费、同一技能和移动锁持续有效、旧 Montage 回调解绑、输入过期和闪避取消。日志：`Saved/Logs/MeleeComboResponsivenessTests.log`。实际 PIE 连招手感仍需实机确认。
