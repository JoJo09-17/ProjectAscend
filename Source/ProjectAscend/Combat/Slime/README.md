# slime 敌人

`AAscendSlimeCharacter` 继承项目的敌人基类，用 `USlimeSimulationComponent` 生成软体外观，保留胶囊移动、GAS 伤害、元素、能量掉落和世界血条。

- 敌人蓝图：`/Game/Blueprints/AI/BP_Slime`。
- 敌人配置：`/Game/Characters/Enemies/Configuration/DA_Slime`，类型为 `UAscendSlimeProfile`，绑定在蓝图的 `Enemy Profile`。
- 当前运行材质：`/Game/ArtAsset/Character/Monster/T1/Slime/MI_Slime`，由 `DA_Slime.SlimeMaterial` 指定；基础材质 `M_Slime` 位于同目录。
- 直接将蓝图放入关卡，或在 `AscendMonsterSpawner` 的 `SpawnEntries` 中将 `MonsterClass` 设为 `BP_Slime`。

默认生命值 80、攻击距离 170、基础攻击伤害 8；前摇 0.35 秒、恢复 0.4 秒、冷却 1.5 秒。上述参数均在 `DA_Slime` 中调整，攻击速度会同步缩放时序。前摇时身体压扁，随后恢复并检查前方球形攻击范围与遮挡，只结算一次伤害。受击和眩晕立即取消待结算攻击；死亡立即停止 AI 和碰撞，软体继续响应最后一击 0.4 秒后停止模拟，默认 3 秒后清理。该敌人不需要骨架或蒙太奇。

`SlimeHurtbox` 是独立的 Pawn 查询胶囊，覆盖玩家正常挥剑高度。`DA_Slime` 的 `Slime | Collision` 中可调 `HurtboxRadius`（默认 60 cm）和 `HurtboxHalfHeight`（默认 90 cm），底部与移动胶囊对齐。它不阻挡移动、不参与导航，死亡后关闭；剑扫掠仍按 Actor 去重，同一刀不会因两个胶囊重复扣血。移动胶囊保持半径 34、半高 44 cm。

每次实际伤害命中都调用独立的粒子冲量，产生定向挤压、弹动和回弹；冲量不受分裂冷却或分块数量限制。`HitImpulseSpeed`（默认 180 cm/s）控制冲击强度，`HitSplitStrength` 控制分裂，设为 0 可只保留冲击。致命伤也走同一冲击入口，`DeathImpactDuration` 控制死亡后短暂模拟时间。普通近战、投射物及技能共用 GAS 受伤入口。

脱离主体的块按可见表面的连通性分组，拥有自己的位置、动量和内部黏性；不会继承主体的追击、起跳、落地挤压或地面高度。核心标记只保留在主体一侧，零散粒子也不会自动回吸。显式回收和两个敌人的融合仍可收拢粒子。

每个可见块配有随模拟更新的 `SlimeBodyHitProxy` 查询碰撞体，位于实际碎块处；`DA_Slime.HitProxyPadding` 调整边缘容差。同一刀打中多个碰撞体仍只扣一次血，遮挡检查使用实际命中的位置。命中会在对应块上产生冲量，并短暂释放受击粒子的速度约束，避免高黏度控制器立即吃掉击退。

Saber 的实际近战伤害窗口和飞剑命中可切开被击中的块，切缝通过移动粒子打开并保留总质量。`bCutOnBladeHits` 控制刀切，`bBladeCutsIgnoreCooldown` 默认开启，使连续有效刀伤不被原主动分裂技能的冷却拦截；分块数限制仍生效。普通弹丸、非刀攻击只产生冲击。碎块共用原敌人的生命值，不生成额外敌人或奖励。

追击通过间歇跳跃完成，地面不持续行走：落地停顿 0.45 秒、轻微压缩蓄力 0.18 秒，再以水平速度 280 cm/s、起跳速度 360 cm/s 跳向目标。参数位于 `DA_Slime` 的 `Slime | Hop`。有导航网格时沿路径拐点跳跃，否则使用带碰撞的直接跳跃；空中不发动近战，落地停止水平速度。受击、眩晕、死亡或失去目标会取消待起跳动作。软体在空中跟随胶囊，普通跳跃落地使用碰撞产生的自然挤压，较重的坠落才使用额外摊平效果。跳跃压缩不使用水洼扩散模式；离地时清除上一跳的落地/摊平恢复窗口，空中不施加地面恢复的竖直限速，避免连续起跳时变成薄片。

## 独立史莱姆融合

`DA_Slime` 的 `Slime | Fusion` 默认开启 `bEnableFusion`，`FusionRadius=100 cm`。两只活体 Actor 中心的三维距离不超过双方阈值的较小值、且中间没有实体遮挡时自动融合；每 0.1 秒检查邻近 Pawn。按稳定顺序选定幸存者，避免同帧互相吸收或重复结算。死亡中的软体不参与融合。

融合保留双方实际粒子的世界位置和速度，再温和聚拢成一个更大的身体。两个初始实例由 2048 + 2048 变成 4096 粒子，体积相加，线性尺寸约为原来的 1.26 倍；连续融合继续累加。受击查询胶囊和血条位置随体型增长，移动胶囊保持原尺寸以保留跳跃和导航行为。当前生命值、最大生命值分别相加，不额外回血；被吸收对象直接销毁，不触发死亡、击杀奖励或掉落。

`USlimeSimulationComponent::AbsorbSimulation` 也可用于组件级融合。组件的 `MaxFusionParticles` 默认 0（不设常规粒子预算）；设置正数后，超预算会保留双方而不融合。重置已融合的身体会保留累计粒子质量。粒子总量和表面重建开销随融合增长，目前没有距离 LOD。

融合由权威端决定，客户端同时存在双方时通过 multicast 执行本地软体融合，并复制幸存者的受击尺寸。尚未实现晚加入或缺失被吸收对象时的完整粒子状态重建，也未做多人联机实测。

## 组件迁移

当前 `BP_Slime` 的 `SlimeSimulation` 使用更黏的敌人配置：`ViscosityStrength=18`、`Concentration=42`、`SpreadConcentration=8`、`SplitStunTime=0.2`。`DA_Slime.HitSplitStrength=5`，减少受击后散开；每次命中的 `HitImpulseSpeed=180` 保持不变。这些是资产配置，不改通用组件的原始默认值。

模拟及重建代码来自 `D:/Quark/SIM/SIM/Source/SIM/Slime`。保留粒子模拟、表面重建、分裂、回收、弹射和落地挤压接口；源工程的玩家 Pawn、输入和 GameMode 不属于敌人配置。

源 `M_Slime.uasset` 使用较新的自定义序列化版本，当前引擎不能直接读取。目标材质由 `RebuildSlimeMaterial.py` 按源 `Tools/create_slime_materials.py` 的节点和参数重新创建；原文件备份在 `Artifacts/SlimeMigration/M_Slime.Source.uasset`。

渲染顶点采用世界坐标，`SlimeSurface` 必须保持绝对位置、旋转和缩放，组件变换为 Identity。角色每帧提供核心位置和速度，模拟在角色更新后执行。死亡应调用 `Deactivate()`。仿真默认每实例 2048 粒子、固定 50 Hz，未加入距离 LOD；独立服务器停用视觉仿真。

## 建立资产与验证

编译 `ProjectAscendEditor` 并启动项目编辑器后运行：

```powershell
python Scripts/RunEditorPython.py Scripts/RebuildSlimeMaterial.py
python Scripts/RunEditorPython.py Scripts/SetupSlimeEnemy.py
python Scripts/RunEditorPython.py Scripts/VerifySlimeAssets.py
& ..\UnrealEngine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe .\ProjectAscend.uproject /Engine/Maps/Entry '-ExecCmds=Automation RunTests Ascend.Combat.Slime+Ascend.Combat.Enemy.Slime+Ascend.Combat.Enemy.HitReaction; Quit' '-testexit=Automation Test Queue Empty' -unattended -nullrhi -nosplash -nopause -stdout
python Scripts/RunEditorPython.py Scripts/VerifySlimeEnemyPIE.py
python Scripts/RunEditorPython.py Scripts/VerifySlimePlayerCombatPIE.py
python Scripts/RunEditorPython.py Scripts/VerifySlimeFusionPIE.py
python Scripts/RunEditorPython.py Scripts/VerifySlimeFragmentsPIE.py
```

Setup 脚本重复运行会保留已调整的配置。PIE 脚本临时生成两只 slime，检查表面、血条、位置跟随、追击玩家并造成伤害、独立实例及死亡清理；不会改写关卡。结果在 `Saved/SlimeAssets.json`、`Saved/SlimeEnemyPIE.json`，截图在 `Saved/Screenshots/WindowsEditor/SlimeEnemy.png`。

`VerifySlimePlayerCombatPIE.py` 使用当前玩家的真实攻击蒙太奇、通知和剑刃扫掠，验证同一地面上正面 120/155 cm 的轻击与重击、超距与背后挥空、连续挥砍击杀、取消前摇无伤害。测试只在临时 PIE 中固定鼠标瞄准朝向，保留攻击期间的 Root Motion，结果保存到 `Saved/SlimePlayerCombatPIE.json`。

`VerifySlimeFusionPIE.py` 使用自动扫描验证 101/100 cm 边界、高差与死亡排除、满血与受伤后的生命叠加、世界血条同步、三只连续融合去重、真实玩家轻击和融合体连续两次 AI 跳跃。记录粒子数量、表面包围盒、身体与碰撞体的位置偏差，并通过 SceneCapture 导出融合前后及空中画面。结果在 `Saved/SlimeFusionPIE.json`，截图以 `Saved/Screenshots/WindowsEditor/SlimeFusion_` 为前缀。

`VerifySlimeFragmentsPIE.py` 使用真实玩家挥刀，检查可见网格切成至少两块、主体连续两次 AI 跳跃时碎块保持独立，以及远离主体碰撞体后的碎块仍能被真刀击中和击退。结果在 `Saved/SlimeFragmentsPIE.json`，截图以 `SlimeFragments_` 为前缀；强制切割仅作为失败诊断，不能替代真实挥刀验收。

软体在 CharacterMovement 更新后读取实际驱动状态，每组物理子步之前更新控制器。角色驱动速度按 PBF 子步数折算，防止身体累计跑到受击胶囊前方；空中保留融合增大后的高度偏移。碰撞、粘度和攻击冲量的原有物理步长保持不变。

无界面自动化显式使用空地图，避免默认地图的渲染组件参与 NullRHI 测试。PIE 验证应在无界面测试进程退出后运行，保证远程 Python 只连接当前编辑器。
