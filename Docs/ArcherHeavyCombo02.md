# Archer Attack_02 重击与混合连招

旧版 Archer 重击资源使用 `/Game/ArtAsset/Animations/Archer/Animation/Sequence/02_Attack/02_Combo_Attack_02` 的四个独立片段，重定向到项目 Manny。轻击继续使用 Attack_05，第三段保留后撤。

玩家轻击链为 X → X → X。第三段前摇即可缓存 Y，按住进入第四段蓄力，松手射箭并沿原轻击第四段向后翻滚；单独长按 Y 也可释放这一动作。连续点 X 会重新进入第一段。键鼠用左键轻击、右键蓄力，手柄用左摇杆在拉弓期间瞄准，回中保留最后朝向。战斗中角色旁显示连招和长按提示。满蓄力默认 1.2 秒，蓄力中仍可方向闪避取消。翻滚位移由动画根骨驱动胶囊，允许衔接的时点配置在松弦 Montage 的 ComboOpen 通知。

## 弓手技能分类（设计）

**攻击派生技**（原称「重击派生」）由攻击动作触发，五元素弓手均可选择已解锁的派生。跳浪箭之前设计的那批效果中，焰烬卷归入独立技能，其余均归入攻击派生技。

**独立技能**按各自的元素归属单独配置。焰烬卷和跳浪箭均属此类。跳浪箭是水系弓箭技能：一级命中后跃向附近尚未命中的敌人；二级沿用同一条弹跳路线，每次命中时留下水泡，将该目标托离地面，水箭继续弹跳。

## 配置入口

- `/Game/Combat/Melee/Profiles/DA_Archer_Manny` → **Archer / Combo / Ranged Light Stages、Ranged Heavy Stages**：数组下标 0–3 对应第 1–4 段。每段配置 Montage、Play Rate、Damage Multiplier。
- **Override Shot** 默认关闭，继承 DA 的 Ranged Light Attack / Ranged Heavy Attack；AI 轻击继承 Enemy Ranged Attack。开启后可为该段单独指定子弹 DA、伤害、速度、碰撞半径和穿透。伤害倍率逐箭计算，蓄力倍率随后应用。
- **Attack Speed Multiplier** × GAS AttackSpeed × 每段 Play Rate 决定播放速度，Notify、Root Motion 和输入等待时间随 Montage 同步。
- 玩家弓手的 X 推进轻击，Y 只用于按住蓄力、松手放箭。短按取消拉弓。唯一跨键派生是 X → X → X → 长按 Y。动作中按错类别不会覆盖已缓存的有效输入，重击收招后重新按 X 从轻 1 开始。剑士和拳师沿用各自的近战规则。只缓存一次输入，有效按键决定下一段，不跳过段数。第四段后回到第一段；超时或取消重置。
- **Ranged Input Buffer Duration** 决定到达衔接时点后的缓存寿命，前摇输入保留到衔接窗口。**Ranged Combo Reset Delay** 决定自然收招后继续连段的有效时间。

旧 Ranged Light Montages / Ranged Heavy Montage 移到 Archer / Legacy，只在对应 Stages 数组为空时兼容旧资源。已有数组时，请修改 Stages。

## 出箭与衔接

Montage 位于 `/Game/Combat/Ranged/Montages/AM_Manny_Archer_Heavy_02_01` 至 `04`。RangedCombat 轨道上的 **Ascend Ranged Combat Event** 控制时间：Release 出箭，ComboOpen 允许衔接，ComboClose 关闭窗口。每个 Release 的 **Shot Index** 在该 Montage 内应唯一，从 0 开始。第三段有两箭（索引 0、1），两箭都释放之后才允许衔接；重复或旧实例的通知不能重复出箭。

初始时间（原速秒）：第一段 0.400 出箭 / 0.500 衔接；第二段 0.633 / 0.767；第三段 0.367、0.733 / 0.867；第四段 0.500 / 0.633。混合时间 0.10 秒。这些时间基于源动作手部轨迹设置，实际手感仍需 PIE 调整。

重击沿用当前穿透箭和子弹 DA；第三段每箭使用该段配置的伤害。可调 Damage Multiplier 改变这段的总伤害。

玩家弓手在持弓阶段可闪避收弓。松开重击后，以 Release 通知为界，箭离弦即可用闪避打断后翻滚。闪避沿移动方向执行，没有可用方向时向角色后方闪避。取消后清除缓存，已发出的箭继续结算。

## 生成与验证

编译模块后在编辑器运行 `Scripts/SetupArcherHeavyCombo02.py`。它仅创建缺少的重定向序列和 Montage，迁移轻击引用、启用三类角色混合连招，保留已调参数和已有 Notify。重跑不覆盖手动调节。

`Scripts/VerifyArcherHeavyCombo02.py` 验证保存后的段数、时序、第三段后撤、Manny 骨架及多时点脚部 IK。`Ascend.Combat.Archer.MixedCombo` 验证两条独立连段、错误输入不抢占缓存，并实际推进 Montage 通知；`Ascend.Combat.Saber.MixedCombo` 同时覆盖 Saber、Fighter 的主角和敌人实例。自动化验证不能代替实机手感验收。

2026-09-21：Editor 模块编译成功；上述资源验证及 Archer 原有 110 个移动序列验证通过。新重击脚部 IK 最大位置误差 0.984 cm、旋转误差 0.858°。完整 `Ascend.Combat` 回归 8 项通过，已有 `Enemy.HitReaction` 的材质初始状态/恢复基线断言仍失败，与此前相同；本次新增的混合连招、受击中断和死亡清理断言均通过。日志：`Saved/Logs/ArcherHeavyMixedCombatVerified.log`；资源报告：`Saved/ArcherHeavyCombo02Verification.json`。尚未进行人工 PIE 手感验收。
