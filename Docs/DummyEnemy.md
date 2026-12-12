# Dummy 受击测试敌人

拖入 `/Game/Blueprints/AI/BP_Dummy`，或在 MonsterSpawner 的 Spawn Entries 中选择该类型。不会主动追击和攻击；保持普通敌人的阵营、锁定、近战/远程扣血、受击动画、Root Motion、死亡与特效处理。

`BP_Dummy → Dummy Profile` 引用 `/Game/Combat/Dummy/DA_Dummy`：

- **Max Health**：默认 99999，初始化当前血量和最大血量。
- **Damage Per Orb**：默认 100，按实际损失的血量累计；60 + 60 会掉 1 个球并保留 20 点进度，单次 250 会掉 2 个球并保留 50 点。治疗不产生掉落，也不清空剩余进度；过量伤害只计算实际扣掉的血量。
- 每次跨过门槛生成一个独立 Energy Orb，能量为当前 Energy DA 的 Energy Per Orb，Niagara 的 User.spawncount 为 1。沿用同一套特效、材质、落地与吸收流程。
- 死亡不会额外再掉一次球；累计不足 100 的剩余伤害不会四舍五入。Dummy 仍然会在血量耗尽后正常死亡。

MeleeCombat 仍直接引用当前 Saber 敌人的 `DA_Saber_Manny`，沿用受击材质 DA、Impact FX DA、伤害/移动锁时序；木头人使用独立骨架，受击动画改由 `DA_Dummy → Hit Montage` 指向 `/Game/Combat/Dummy/AM_Dummy_Hit`（来自导入的 `SQ_hit`），经 `ABP_Dummy` 的 `HitReactionSlot` 播放。模型使用 `/Game/ArtAsset/Character/Character/Dummy/木头人`，材质实例 `MI_Dummy_Toon` 使用原模型漫反射贴图，并支持共享受击描边参数。Energy 组件直接引用当前能量 DA。Dummy 的训练数值独立于普通敌人，不修改普通敌人的血量或掉落数量。

创建脚本：`Scripts/SetupDummyEnemy.py`。自动测试：`Ascend.Combat.Enemy.Dummy`，另运行 `Ascend.Energy` 检查正常死亡掉落和吸收回归。初始化不会生成球，重复初始化不会回血或重复订阅；独立 Dummy 的累计互不影响。场景中的原有敌人和刷怪配置保持原状。

Validation (2026-09-21): Editor module build succeeded. Ascend.Combat.Enemy.Dummy and Ascend.Energy.{Defaults,Drop,Absorb} all passed; see Saved/Logs/DummyEnemyTests.log. Human PIE validation is still pending.

2026-09-24 模型替换：Development Editor 编译通过；编辑器 PIE 中 5 个场景 Dummy 均实例化 `ABP_Dummy`，新模型、材质、Montage、104 cm 半高 / 72 cm 半径碰撞体和落地偏移引用检查通过。带渲染的 `Ascend.Combat.Enemy.Dummy` 回归通过，覆盖专用受击 Montage、移动锁、贴花与 Niagara 命中特效、掉球和死亡；NullRHI 下既有 Niagara 命中粒子断言仍失败。尚未人工确认画面方向和受击手感。
