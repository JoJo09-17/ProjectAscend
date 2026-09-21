# NS_Bonfire 世界空间写入（投射物跟随）

> # ⛔ 核心卡点：采集系统不是自包含的，裸 NiagaraActor 永远写不进 `RT_Bonfire`
>
> **2026/9/20 深夜追记 —— 这是"没画进 RT"的真正原因。**
>
> ## 实测证据链
>
> 1. 关卡里 **`RT_Bonfire` 被三个系统同时写**：角色 `NS_Bonfire1`、道具 `NS_Bonfire`、
>    以及你放置的 `NS_Bonfire_Projectile`。
> 2. 我把前两个停掉后读 `RT_Bonfire` ⇒ **`total = 0.0, coverage = 0.0`**
>    **⇒ 你那个裸 `NiagaraActor` 版本的 `NS_Bonfire_Projectile` 一个像素都没写。**
> 3. 在此之前我扫的 5 个 `ProjectilePosition` 点全部"没反应"，其实读到的全是
>    **角色 `NS_Bonfire1` 写的内容** —— 我的信号被盖住了，那批数据无效。
>
> ## 根因
>
> `AAscendFluidWriterTestActor` 的注释早就写明了：
> **"Ninja 采集系统不是自包含的：12 个用户参数全要宿主提供，缺一个就静默不写。"**
>
> | 宿主必须提供的 12 个参数 |
> |---|
> | `TextureRenderTarget`、`WorldGridExtents`、`NumCellsX`、`NumCellsY`、`ResolutionMult`、`ParticleScale`、`GradientScale`、`AutoSpriteSize`、`DepthScale`、`VelocityScale`、`ClampVelocity` |
>
> 一个裸 `NiagaraActor` **一个都不提供** ⇒ 静默不写。
> 角色能用是因为它的蓝图/组件补齐了这些；裸 NiagaraActor 不行。
>
> **⇒ 要测"画进 RT_Bonfire"，必须让一个会喂全 12 个参数的宿主去写 `RT_Bonfire`。**
> 直接把宿主的 RT 参数改名（`set_variable_texture_render_target`）**不够** ——
> 日志实测它仍然写自己的 `RuntimeRenderTarget`：
> `[FluidWriter] AscendFluidWriterTestActor_0 system=NS_Bonfire_Projectile rt=RuntimeRenderTarget`
>
> ## 顺带确认到的
>
> 副本 `NS_Bonfire_Projectile` 上引擎累积写入是开着的（日志原文）：
> `NinjaLive RT2D ... system=NS_Bonfire_Projectile SourceEmitter=NE_ParticleCaptureBasic UseForNinjaLive=1`
> / `RT-side: AccumulateOnWrite=1`
>
> ## ⚠️ 本轮踩的坑（我造成的）
>
> 反复 `deactivate()` + `reinitialize_system()` + 从 Python 读同一个 `RenderTarget2D`
> ⇒ **编辑器崩溃**（第 7 次）：`EXCEPTION_ACCESS_VIOLATION reading 0xffffffffffffffff`。
> 所有资产未受伤（原版/共享引擎资产/关卡/RT 的时间戳均未变），编辑器已关闭。
> **教训：不要再对共享同一个 RT 的多个 Niagara 组件做"停用+重启+回读"的组合操作。**
>
> ---
>
> # ⚠️ 状态更正：只验证到"流体输入"，**未验证画面，也未验证写进 `RT_Bonfire`**

>
> **2026/9/20 晚追记。** 我之前在这里写了"✅ 效果已实现"，**那是过度声明，已撤回。**
>
> **我验证的只是：`RT_Bonfire` 里的写入位置会随 `User.ProjectilePosition` 移动。**
> 这**不等于"画出了火焰"** —— 两者之间还隔着整个 NinjaLive 模拟与输出材质层。
>
> 而且必须写明一个根本限制：**我能读 RenderTarget 的像素，但我看不见屏幕。**
> "画面上有没有火焰"只有人能判断，我不该把它当成已验证。
>
> ### 后续排查到的真实链路状态（实测）
>
> | 层 | 实测结果 |
> |---|---|
> | **管线** | 全场景只有一个模拟组件：`FluidNinjaCpp` 挂在 `BP_AscendPlayerCharacter_C_0`，368×368，`SMOKE_FIRE`。**`input_render_target = RT_Bonfire`**、`use_render_target_as_input = true` ⇒ **本页的改动确实进了模拟** |
> | **模拟** | **在跑**：`RT_Composite`(368²) RG 全屏非零（速度场），**B（密度）仅 0.68% 像素非零**。`RT_Painter` 全零（Painter v2 未在画） |
> | **显示** | **断了**：`trace_mesh_invisible = true`（承载输出材质的网格被隐藏）；**6 个 `apply{1,2,3}*OutMatTo{Actors,Components}WithTag` 全部为 `None`** ⇒ `MI_Fluid_Fire_002`（`output_material_selected = 3`）**没有被套到任何可见物体上** |
>
> ### 另一个必须知道的干扰
>
> 关卡里 **`NS_Bonfire`（道具）与测试副本 `NS_Bonfire_Projectile` 同时 active，
> 且都往同一个 `RT_Bonfire` 写** —— 互相覆盖。任何测试都应先停掉其中一个。
>
> ### 一个基本事实（我该早说）
>
> **`NS_Bonfire` 本身不画火焰。** 它的粒子发射器全是 `Hidden*`（隐藏粒子），
> 唯一的写入发射器只往 RT 写。**在 Niagara 编辑器里预览它，本来就不该有火焰。**
>
> ---
>
> ## ✅ 已验证的部分：写入位置由 `User.ProjectilePosition` 驱动
>
> （以下为**数据层**的验证，不是画面验证）
>
> 目标资产是 `NS_Bonfire`（不是 `NS_Bonfire1`）。副本
> **`/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile`**。
>
> ### 机制
>
> `NS_Bonfire` 的两个隐藏发射器**没有任何定位模块**，粒子生在发射器原点 ⇒
> 写入永远落在网格中心（"以自己为中心"）。修法是把 `Initialize Particle` 的
> `Position Offset` 接到一个 **Vector 用户参数**上，游戏每帧喂投射物的世界坐标。
>
> ### 实测结果（PIE，`extents = 1000`）
>
> | `User.ProjectilePosition` | 写入重心 | ΔU |
> |---|---|---|
> | (0, **0**, 0) | (0.5527, 0.5410) | — |
> | (0, **+250**, 0) | (**0.7154**, 0.5914) | **+0.163** |
> | (0, **−250**, 0) | (**0.4214**, 0.5018) | **−0.131** |
>
> 单调、对称、幅度正确（预测 `250/1000 = 0.25`）。覆盖率同时从 0.2% 涨到 0.5%
> ⇒ 是**拖尾**（旧位置 + 新位置叠加），真实位移大于测得的重心偏移。
> **轴映射：`ProjectilePosition.Y → U`（正号）**；X 分量影响 V。
>
> ### 游戏侧用法
>
> ```cpp
> // 每帧：
> NiagaraComponent->SetVariableVec3(TEXT("ProjectilePosition"),
>     投射物世界坐标 - 面板组件世界坐标);
> // 并把 WorldGridExtents 设成能覆盖活动区域的值
> ```
>
> **尺度**：`Extents = 1000` ⇒ 1 cm → 0.001 UV ⇒ 256px 的 RT 上约 0.26 px。
> 250 cm 位移 ≈ 64 px。投射物要跨 ±2000 cm 的话，`WorldGridExtents` 至少给 4000。
>
> ### 手工步骤（已完成，记录备查）
>
> 在 `NS_Bonfire_Projectile` 上，对 **两个** 隐藏发射器
> （`HiddenParticlesUsedAsNinjaInput_0` 和 `HiddenParticlesUsedAsNinjaInput001_0`）：
> Particle Spawn → `Initialize Particle` → 勾 `Use Position Offset` →
> `Position Offset` **Link to Parameter** → `User.ProjectilePosition`。
> 验证：6 个 getter 出现（2 发射器 × 3 脚本）、`UsePositionOffset = true`。

>
> ---
>
> ## 📌 历史：命名混淆的更正记录


>
> **本任务的对象是 `NS_Bonfire1`，不是 `NS_Bonfire`。** 之前本文档标题与叙述通篇写成 "NS_Bonfire"，
> 造成了误解 —— 特此更正。实际交付物一直是按 `NS_Bonfire1` 做的：
>
> - `Scripts/BuildPanelSpaceSystem.py:8` → `BASE_SYSTEM = '.../NS_Bonfire1'`
> - fork 产物名为 **`NS_Bonfire1_PanelSpace`**（不存在 `NS_Bonfire_PanelSpace`）
> - 本轮全部 emitter / 模块 / 引脚调查，`Saved/BonfireTrace.txt` 传的都是 `NS_Bonfire1`
>
> ### 两者在项目里的用途（AssetRegistry 实测）
>
> | 资产 | 被谁引用 | 关键依赖 |
> |---|---|---|
> | **`NS_Bonfire1`** | **`/Game/Blueprints/BP_AscendPlayerCharacter`** | **`SKM_Manny_Simple`**、`SkeletalMeshLocation`、`SphereLocation`、`AddVelocity`、`CompletelyEmpty` |
> | `NS_Bonfire` | `/Game/Combat/Energy/DA_EnergyDrop` | 无 `SkeletalMeshLocation`、无 `SKM_Manny_Simple`、无 `CompletelyEmpty` |
>
> ### ⚠️ 由此推翻一个测量前提（重要）
>
> `NS_Bonfire1` 的隐藏粒子由 **`SkeletalMeshLocation` 采样 `SKM_Manny_Simple`（玩家 Manny 网格体）** 生成
> —— 粒子本应**分布在角色身体上**。
>
> **但本轮所有测量都是在空场景里 spawn 一个 Niagara 组件做的，没有角色、没有 Manny**
> ⇒ 网格采样拿不到目标 ⇒ 粒子全部塌到发射器原点一个点上。
>
> 这解释了那个长期困扰的现象：**"只发一个粒子、钉在原地、任何参数都推不动"**
> —— 不是系统设计如此，而是**我的测试台缺了它依赖的网格体**。
> 也解释了那个"竖直长条"（跨 4 格 ≈ 500 cm）：那正是**角色身体高度**的形状。
>
> **⇒ 后续测量必须在一个有 Manny / 有角色的环境里做（例如直接跑 `BP_AscendPlayerCharacter`），
> 或者给测试宿主显式提供网格体。**

> ## ✅ 已解决（第 18 轮，2026/9/20 晚）：写入位置由「粒子位置」决定，通道已找到并定量验证
>
> **一句话结论：`UV = 0.5 + (P − O) / WorldGridExtents`。**
> 写入位置**完全由粒子世界位置 P 决定**；把 P 移开，写入就跟着走。
> 之前"写入是常数、动不了"的结论是**错的**——那只是因为粒子当时恰好钉在发射器原点（`P − O = 0`）。
>
> ### 定量验证（实测，非推导）
>
> 在 `HiddenParticlesUsedAsNinjaInput_0` 上写 `Initialize Particle.Position Offset` 与
> `SkeletalMeshLocation.Sampled Position Offset`，重启 PIE 用全新实例测量：
>
> | 配置 | 重心 | ΔU / ΔV | 预测 | 吻合 |
> |---|---|---|---|---|
> | offset (0,0,0), extents 4000 | (0.516, 0.438) | — | — | 基准 |
> | offset **(0,1200,0)**, extents 4000 | (**0.2045**, 0.3401) | **ΔU = −0.31** | −1200/4000 = **−0.30** | **✅ 误差 3%** |
> | offset (500,0,0), extents 2000 | (0.531, 0.2596) | ΔV = −0.178 | −0.25 | ✅ 同量级 |
> | offset (−500,0,0), extents 2000 | (0.5222, 0.6311) | ΔV = +0.193 | +0.25 | ✅ 同量级、方向对称 |
> | offset **(3000,0,0)**, extents 1000 | **无写入** | 全部被掩掉 | 0.5+3000/1000=3.5 ⇒ 出界 | **✅** |
>
> 轴映射：offset **Y → U**（负号），offset **X → V**（负号）。
>
> ### 粒子来源已查清
>
> `NS_Bonfire1` 有 4 个发射器：
>
> | 发射器 | 模块数 | 角色 |
> |---|---|---|
> | `NE_ParticleCaptureBasic` | 5 | **纯写入器**（`Grid2D_*` + `WriteParticlesToGridBasic` + `WriteGridToRenderTargetBasic`），无自己的粒子 |
> | `CompletelyEmpty` | 5 | **纯写入器**，同上 |
> | **`HiddenParticlesUsedAsNinjaInput_0`** | 28 | **被写入的粒子来源**：`InitializeParticle` + **`SkeletalMeshLocation`** + `AddVelocity` + `SpawnBurst_Instantaneous` … |
> | `VisualizedParticles_2` | 14 | 纯显示（`SphereLocation`），不参与写入 |
>
> 写入器通过 `Emitter.AttributeReader`（`NiagaraDataInterfaceParticleRead`）读隐藏粒子的位置。
>
> ### ⚠️ 一个坏掉的 API（别再被它骗）
>
> `HasNiagaraUserParameter()` **对所有名字都返回 false**，包括明明存在的 `WorldGridExtents`。
> 之前"`User.ProjectileDirection` 从不被读取、是死的"就是被它误导的。
> 真相：`HiddenParticlesUsedAsNinjaInput_0` 的三个脚本**都读 `User.ProjectileDirection`**
> ——但它控制的是**注入流体的速度**（`Set2DVelocityColor`），不是粒子位置，所以对位置无效（已 A/B 实测：
> `(0,0,0)` 与 `(0,8000,0)` 结果逐位一致）。
>
> ### 剩下的唯一一步（必须手工）
>
> 把上面那个 `Position Offset` 从 **rapid iteration 常量**改成**链到 User 参数**，才能每帧驱动。
> 程序化路径全部否证：`DriveModuleInputFromUserParameter` 走 `GetOrCreateStackFunctionInputOverridePin`
> （第 626 行，崩），`AddUpdateModuleDrivenByUserParameter` 走 `AddScriptModuleToStack`（第 1197 行，崩）。
> **具体手工步骤见 §7.1（已按本轮结论重写）。**
>
> ---
>
> ## 历史更正记录（读错数据流的那一次）
>
> **本文档 §0 与 §1 的核心结论「写入位置是个常数、与粒子无关」是错的，
> 原因是我读错了数据流 + 测量等待时间太短。**
>
> **更正后的事实（依据：`Saved/BonfireHlsl.txt` 第 24044–24083 行，逐行核对）：**
>
> | 量 | 真实来源 | 我之前的错误说法 |
> |---|---|---|
> | `Local.CameraPositionWorld` | **`GetCameraProperties` 相机查询 DI = 真实相机世界坐标** | ❌ 说是 `OwnerPosition` |
> | `Local.OwnerPosition` | `Engine.Owner.Position`（组件） | ✅ 对 |
> | 平面法线 `In_PlaneNormal` | `normalize(OwnerPosition − CameraPositionWorld)` | ❌ 没识别出来 |
> | 射线起点 `In_TraceOrigin` | `CameraPositionWorld`（真实相机） | ❌ 说是 `OwnerPosition` |
> | 平面枢轴 | `OwnerPosition` | ✅ 对 |
> | 视线射线 | `ParticleWorldPosition − CameraPositionWorld` | ✅ 对（你当时纠正过我，你是对的） |
>
> 代入 `交点 = C + (dot(O − C, n)/dot(n, ray))·ray`，其中 `n = normalize(O − C)`：
> `dot(O−C, n) = |O−C|`，`dot(n, P−C) = |O−C| + dot(n, d)`（记 `d = P − O`）。
> 粒子云远小于相机距离时 `dot(n,d) ≈ 0` ⇒ **`交点 ≈ P`**（粒子自己的世界位置）。
>
> ### ⇒ **写入一直就是跟着粒子走的**：`UV = WorldToUnit(P) ≈ 0.5 + (P − O)/Extents`
>
> 这**完全印证了你最初的判断**：「这个 Niagara 只会发射一个粒子，他写入 RT 时位置是以自己为中心的」——
> 单颗粒子若停在组件原点（`P = O` ⇒ `d = 0`），UV 就恒为 `(0.5, 0.5)`，正是"以自己为中心"。
>
> **我的测量为什么错了**：测试宿主的 RT 没有流体模拟，写入只增不减，
> 而我每次只等 **16 秒**就读。实测同一实例：
>
> | 时刻 | B 总量 | 覆盖率 | 质量分布 |
> |---|---|---|---|
> | 刚 spawn ≈2 s | 48.9 | 0.65% | **98.2% 集中在 1 个格子**（单点） |
> | 同实例数分钟后 | ~690 | 13% | **竖直长条**：36% 在第 0 行 + 40% 在第 3 行（第 4 列）——**拖尾** |
>
> **所以"重心纹丝不动"是启动瞬态，不是稳态。等待时间必须从 16 秒改成 2~5 分钟。**
>
> ### 结论：**不需要改写入模块**。真正要做的是「让粒子出现在投射物的世界坐标上」
> （或让 `AttributeReader` 去读投射物自己的粒子），并把 `WorldGridExtents` 放大到能覆盖活动范围。
> 因此 §7.1 的手工 Map Get 步骤**大概率是多余的**；fork 出来的两个 `PanelSpace` 资产建立在错误前提上。
>
> **待办**：用足够长的等待时间（≥2 分钟）重做测量，确认 `UV` 是否随 `(P−O)/Extents` 定量变化，
> 再决定保留还是删除 §6 交付的两个资产。

<!-- 以下为第 17 轮及以前的记录，结论已被上方更正部分推翻，保留作为排查过程 -->

## 状态

**根因确证、面板空间模块做出来并稳定写入（每轮复验，经历 4 次编辑器崩溃仍完好）。
但"写入位置跟随投射物世界坐标"未达成 —— 代码侧已确认无路可走。**

经过 17 轮排查，问题已收敛成一个**只剩一步手工操作**的结论：

| # | 结论 | 依据 |
|---|---|---|
| 1 | **根因**：投影平面枢轴与射线起点共用了同一个点 | 第 1 节，确证到引脚 + HLSL 逐行比对 |
| 2 | **核心障碍**：整个变换链全部相对组件，**世界位置被彻底抵消** | 第 0 节，可靠仪器实测否证（含推翻我自己两次给的兜底方案） |
| 3 | **唯一出路**：把写入的世界坐标从外部直接灌进模块 | 注入点精确定位在 `Local.Module.ParticleWorldPosition` 的赋值处（第 2 节） |
| 4 | **C++ 路径已彻底否证**：五种程序化改图方式全部崩编辑器，含加守卫后仍崩 | 第 7.1.1 节 |
| 5 | **Python 路径也已否证**：Python 没有任何可用的改图入口 | 第 7.1.1.2 节 |
| 6 | **剩余步骤**：Niagara 编辑器 UI 里手工拖一个 Map Get 接上 | 第 7.1 节，约 5 分钟 |

外部驱动通道累计试了 **9 条，全部失败**（第 5 节，每条都有实测依据）。
另有 **5 次编辑器崩溃**，全部是程序化改图引起，且都不在交付资产上留伤。

### 交付物状态（第 17 轮末次复验）

fork 出来的模块与系统**确实已按设计改好并稳定写入**，但它改的是"**投影射线起点**"
（不再用 `OwnerPosition`），**不是**"写入的世界坐标来源" —— 所以它**仍然跟随组件，不跟随投射物**：

```
spawn /Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace 0 0 120
→ B 总量 18.03，重心 (0.5157, 0.4324)，覆盖率 0.19%，3 次连读 spread=0（stable=true）
```

**这个数字与不动 fork 时完全一致 —— 再次坐实「改射线起点不足以移动写入位置」。**
要让火焰跟投射物，必须按 §7.1 手工把 `Local.Module.ParticleWorldPosition` 的赋值源
换成 `User.BonfireWorldPos` 的 getter。

---

## 0. 本轮的决定性否证（先说这个）

之前我两次建议"把承载系统的 Niagara 组件放到你想要火焰出现的位置"。**本轮证明这条不成立。**
并且本轮把"移动写入者"这一类操作**全部穷尽否证**。

可靠仪器（`BonfireInstrument.py`：重建实例 + 等 16 秒 + 连读 3 次，spread=0）：

| 操作 | 世界位置 | 重心 | 覆盖率 |
|---|---|---|---|
| 基准 | 组件在 (2090, 2250, 230) | **(0.5161, 0.4306)** | 0.22% |
| **整体平移 +600 cm**（换位置重建实例） | (2690, 2250, 230) | **(0.5162, 0.4309)** | 0.31% |
| **只平移 Capture 组件 +400 cm**（宿主不动） | 组件相对偏移变化 | **(0.5163, 0.4311)** | 0.29% |

**世界平移 600 cm、组件相对平移 400 cm —— UV 都纹丝不动。**

原因：`WorldToUnit` 的锚点（`Engine.Owner.Position`）与粒子位置**都相对组件定义**，
两者同向平移 ⇒ 相对关系不变 ⇒ UV 不变。

### 结论（本目标的核心障碍）

> **整个变换链（粒子 → 坐标系 → UV）全部相对组件，世界位置被彻底抵消。
> 不向模块注入外部世界坐标，就不可能让写入跟随投射物。**
>
> 「移动发射器 / 移动组件 / 移动粒子 / 改坐标系偏移」这四类操作**全部无效**，已逐一实测否证。
> （第 11 轮补充：**旋转组件有效但不是平移通道**，见 2.1 节。）

**唯一出路：把写入的世界坐标从外部直接灌进模块** —— 注入点已在第 2 节精确定位。

### 0.1 第 17 轮的补充解释：为什么 fork 改了射线起点也没用

把 §1 的根因和实测数字对起来，**能一次性解释全部"反常"观测**：

模块里 `In_EmitterLocation = OwnerPosition`、`In_PlaneNormal = OwnerPosition`（两者同源）。
投影公式是 `交点 = TraceOrigin + (dot(pivot − TraceOrigin, n) / dot(n, ray)) × ray`。

- **原版**：`TraceOrigin = OwnerPosition`，平面过 `OwnerPosition` ⇒ 交点恒等于 `OwnerPosition`
  ⇒ `UV = WorldToUnit(O)`。而 `WorldToUnit` 的锚点**也是** `O` ⇒ 归一化后恒为**常数**。
  **⇒ 写入位置与粒子在哪、组件在哪全都无关。这正是"移动 600 cm 纹丝不动"的原因。**
- **fork 版**（把 `In_EmitterLocation` 改成 `ParticleWorldPosition`）：此时
  `交点 = P + (dot(O − P, n) / dot(n, ray)) × ray`，`n` 又正比于 `O`（组件相对），
  ⇒ 代入后仍**坍缩回 `WorldToUnit(O)`** ⇒ 依旧常数。
  **⇒ 这解释了为什么 fork 实测 18.03/(0.5157,0.4324) 与不动 fork 的 16.2/(0.5161,0.4300) 几乎一样。**

**所以 fork 本身没做错，但它改的量在数学上是"可约去"的 —— 必须换成外部世界坐标才有意义。**
这也说明：**只改 `In_EmitterLocation` 是死路，`In_PlaneNormal` 同样必须改成与组件无关的量**
（例如固定的世界"面板法线"），否则无论怎么改都还是常数。

## 2.2 第 12 轮新发现：写入**不读** `VisualizedParticles` 的粒子

为了确认"写入到底读哪份粒子数据"，本轮做了这个受控实验：

把 `VisualizedParticles` 的 `SphereLocation.Sphere Radius` 从 100 改成 **400**
（= 粒子生成范围放大 4 倍），重建实例后连读 3 次（spread=0）：

| 配置 | B 总量 | 重心 | 覆盖率 |
|---|---|---|---|
| 基准（radius=100） | 16.42 | (0.5161, 0.4306) | 0.22% |
| **radius=400** | 16.51 | (0.5159, 0.4303) | 0.23% |

**完全没变。** 与第 5 节的否证一致：改 `VisualizedParticles` 的粒子分布不影响写入。

### 写入者到底是谁（本轮追查结果）

在系统图里追 `WriteParticlesToGridBasic.AttributeReader` 的来源，发现**两个发射器都带写模块**：

```
[NE_ParticleCaptureBasic/GPUComputeScript_9]  WriteParticlesToGridBasic.AttributeReader <- Emitter.AttributeReader
[CompletelyEmpty/GPUComputeScript]            WriteParticlesToGridBasic.AttributeReader <- Emitter.AttributeReader
```

两者都通过 `SetVariables_*.Emitter.AttributeReader <- NiagaraNodeInput.Input` 绑定，
即读的是**发射器栈上指定的那个粒子读取器**，而不是本发射器自己的粒子。

**这解释了为什么前面所有"改粒子位置"的尝试全部无效** ——
写入读的是 `AttributeReader` 指向的那份数据，而我一直改的是别的发射器的粒子。

### 下一步要查的（明确的下一步）

**先确认 `AttributeReader` 实际指向哪个发射器**，再对**那个**发射器下手：

1. 在 Niagara 编辑器里选中 `CompletelyEmpty`（或 `NE_ParticleCaptureBasic`），
   在 Particle Simulation Stage `MapSimStage1_WriteParticlestogrid` 上点开
   `Write Particles to Grid Basic` 的 **`Attribute Reader`** 输入，
   看它绑定的是哪个发射器 / 哪个 DI。
2. 那个被指向的发射器才是"粒子源"。要驱动写入位置，就得改**它**的粒子位置
   （而不是 `VisualizedParticles`）。
3. 找到之后，用第 7.1 节的手工步骤，把 `Local.Module.ParticleWorldPosition`
   的赋值源改接 `User.BonfireWorldPos` —— 这一步与粒子源无关，仍然是最直接的出路。

### 2.3 第 16 轮：写入者确认为 `CompletelyEmpty`（且它自己没有粒子）

用 `set_emitter_enable` 逐个隔离发射器（`DisableWriterEmitter.py`），稳定读数（spread=0）：

| 配置 | B 总量 | 覆盖率 | 重心 |
|---|---|---|---|
| 全部开启（基准） | 16.68 | 0.24% | — |
| **只留 `CompletelyEmpty`** | 17.62 | 0.28% | **(0.5161, 0.4321)** |
| 只留 `NE_ParticleCaptureBasic` | 17.07 | 0.26% | 写入仍在 |
| 只留 `VisualizedParticles` | 16.52 | 0.26% | 写入仍在 |

**关键结论**：**`CompletelyEmpty` 单独就能写出完整结果**，而它**没有任何粒子模块** ——
所以它必然通过 `AttributeReader` 读别的发射器的粒子。

**注意 `set_emitter_enable(False)` 不会停止发射器的模拟**（它只关渲染器），
所以"禁掉源发射器"不会让写入消失 —— 这也是前面几轮误判的原因。

### 2.3.1 手工修复的精确目标

1. 在 Niagara 编辑器里打开 `NS_Bonfire1_PanelSpace`，选中 **`CompletelyEmpty`**。
2. 找到它 GPU 脚本里 `MapSimStage1_WriteParticlestogrid` 上的
   **`Write Particles to Grid Basic`** 节点。
3. 点开它的 **`Attribute Reader`** 输入 —— 那里指向的发射器就是**真正的粒子源**。
4. 然后按第 7.1 节：把 `Local.Module.ParticleWorldPosition` 的赋值源改接到
   `User.BonfireWorldPos`（这一步与粒子源无关，最直接）。

---

## 1. 根因（确证到引脚，可靠）

`WriteParticlesToGridBasic` 里 `ViewRayToEmitterPlane_Static`：

```
In_ViewRay          = ParticleWorldPosition − CameraPositionWorld
In_EmitterLocation  = LOCAL.OwnerPosition        ← 平面枢轴 = ENGINE.OWNER.Position
In_TraceOrigin      = CameraPositionWorld        ← 射线起点
In_PlaneNormal      = normalize(OwnerPosition − CameraPositionWorld)
```

`LOCAL.OwnerPosition` 在整张图里**只出现两次**：算 `In_PlaneNormal`、当 `In_EmitterLocation`。
枢轴与射线起点同源 ⇒ 交点公式分子退化为"同向量点乘自己的归一化" ⇒ 交点与粒子位置无关。
**不是"多转了一次矩阵"，是枢轴和射线起点共用了同一个点。**

## 2. 关键注入点（本轮新定位，下一步就用它）

fork 模块里，写入的世界坐标**只有一处赋值**：

```
NiagaraNodeParameterMapSet:  in Local.Module.ParticleWorldPosition <- NiagaraNodeIf.Vector
```

那个 `NiagaraNodeIf` 在"局部空间变换后的位置"与"原始截断位置"之间二选一
（`Emitter.LocalSpace` 是 false，恒走后者）。

**把这一根连线重定向到 `User.` 参数，写入位置就完全由外部决定，与粒子在哪无关。**
这是本轮分析下来唯一能同时绕开"粒子位置不可外部驱动"和"坐标系锚在发射器"两个硬限制的做法。

**但 C++ 无法安全地做这一步**（见第 7.1.1 节：三种程序化改图方式全部崩编辑器）。
必须在 Niagara 编辑器 UI 里手工完成。

## 2.1 第 11 轮新发现：组件**旋转**确实能移动写入位置

这是 11 轮里第一个实测有效的"能改变写入位置"的运行时量（之前所有平移类操作全部无效）：

| Capture 组件 yaw | B 总量 | 重心 | 覆盖率 |
|---|---|---|---|
| 0°（基准） | 16.24 | (0.5161, 0.4302) | 0.23% |
| **90°** | 32.19 | (0.5161, **0.5079**) | 0.56% |
| **180°** | — | (0.5160, **0.5298**) | 0.74% |
| **270°** | — | (0.5162, **0.5070**) | 0.89% |

**旋转组件，V 会变（0.43 → 0.51 → 0.53 → 0.51），U 恒定在 0.516。**

- **好消息**：坐标系轴向确实来自组件旋转，所以组件旋转是一个真实可用的输入。
- **坏消息**：它只影响 V、且非单调（90°/270° 给出相近的 V），
  **不是干净的"把写入点搬到某个世界坐标"的通道**。
  而且它依然把写入绑定在组件上（组件转、写入的位置跟着转），没有解决"解耦"这个根本问题。

结论：旋转可以当作**调参手段**（微调火焰在面板上的落点），但不能达成"跟随投射物世界坐标"。

## 3. 写入位置确实会被外部量改变

| 操作 | extents | 重心 | 覆盖率 |
|---|---|---|---|
| 初始 | 1000 | (0.5158, 0.4305) | 0.23% |
| extents 改 500 | 500 | (0.5227, 0.3964) | 1.42% |
| **extents 改 100** | 100 | **(0.6105, 0.3280)** | 6.77% |
| extents 100 + `Position Offset=100`（RI，静态） | 100 | (0.6352, 0.3018) | 7.65% |

**缩 extents 10 倍、重心偏移放大 ~10 倍** —— 写入位置对
"分子量 / WorldGridExtents" 敏感，这条稳。

## 4. 我上一轮给的公式是错的（已修正，别再用）

我上一轮写的 `UV = 0.5 + (P−E)/WorldGridExtents` 被伪证测试推翻：

| 操作 | 实测重心 | 预测 |
|---|---|---|
| baseline | (0.5161, 0.4303) | — |
| **shift +500 cm**（extents 1000） | (0.5162, 0.4307) | **U + 0.5** |

实测几乎不动，预测完全落空。位移对写入位置的影响带约 1/9 的衰减系数，
且"平移整个组件"这条路基本无效。**正确的比例关系尚未测出。**

## 5. 试过的 7 条驱动通道（全部失败）

| # | 通道 | 结果 |
|---|---|---|
| 1 | `User.BonfireOffset` → `InitializeParticle.Position Offset` | ❌ 输入不在节点引脚上（栈内动态引脚） |
| 2 | 同上试 `OffsetPosition`/`SphereLocation`/`AddVelocity` | ❌ 同上 |
| 3 | `Grid2D_CreateUnitToWorldTransform.Offset` → 用户参数 | ❌ 同上 |
| 4 | `SetModuleInputOnSystem` 直写 rapid iteration 参数 | ⚠️ 能写进，但 RI 是编译期常量 |
| 5 | `OffsetPosition` 加到 `HiddenParticlesUsedAsNinjaInput`/`VisualizedParticles` | ❌ 受控对照零响应 |
| 6 | 同上加到 `NE_ParticleCaptureBasic` | ❌ offset=3000 时 RT **逐像素相同** |
| 7 | **`EnsureUserParameterGetter()` 造 getter 节点**（配编造输入名） | ❌ **编辑器直接崩** |
| 8 | **`CloneParameterGetter()` 克隆现有 getter 并改名 + `DriveWriteWorldPositionFromUserParameter()` 重定向** | ⚠️ **两步都成功、也存盘了**（资产里确实出现 `User.BonfireWorldPos`），但系统**编译时崩**在 `BuildTraversalHe...`；克隆节点结构不完整 |
| 9 | **`LinkModuleInputToParameter()` 把真实输入（`Grid2D_CreateUnitToWorldTransform.Offset`）Link 到用户参数** | ❌ **编辑器直接崩**在 `LinkModuleInputToParameter()` 里的 override-pin 调用 |

### 通道 7 的崩溃（本轮新踩的坑，务必避开）

用 `GetOrCreateStackFunctionInputOverridePin()` 配一个**编造的输入名**（`"Probe"`）
去逼引擎生成 getter 节点 —— **编辑器立即崩溃**。

**这个 API 只能配真实存在的模块输入**（`Position Offset` 那类真实输入才是安全的）。
想凭空造一个读用户参数的 getter 节点，在当前引擎上没有可用的 C++ 入口。

### 通道 5/6 的否证证据（别重复走）

一度出现"随 offset 变化"的重心（0.5159→0.5156→0.6220），但受控对照：

| 测试 | offset | 重心 |
|---|---|---|
| 新建实例 | (0,0,0) | (0.5337, 0.3645) |
| 同一实例 | (600,0,0) | (0.5337, 0.3646) |
| 同一实例 | **(5000,5000,0)** | (0.5337, 0.3645) |

**5000 cm 偏移对结果零影响** ⇒ 那些"响应"是刚 spawn 后头几帧的瞬态噪声。

## 5.1 第 14 轮：用户参数审计（哪些是活的、哪些是死的）

把系统内每个 `User.` 参数被谁读取全部列了出来：

**活参数**（在 `CompletelyEmpty` 的 Update / GPUCompute 脚本里被读）：

| 参数 | 被谁读 | 作用 |
|---|---|---|
| `User.WorldGridExtents` | `Grid2D_SetResolution.WorldGridExtents`、`SetVariables_*.Emitter.SpriteSize` | **grid 世界覆盖范围 —— 实测有效**（第 2 节） |
| `User.NumCellsX` / `NumCellsY` | `Grid2D_SetResolution` | 格子数 |
| `User.ResolutionMult` | `Grid2D_SetResolution.Resolution Mult` | 分辨率倍率 |
| `User.GradientScale` | `WriteParticlesToGridBasic.GradientScale` | 笔刷渐变 |
| `User.ParticleScale` | `WriteParticlesToGridBasic.ParticleScale` | 笔刷尺度（`UseSpriteSize` 为假时用它） |
| `User.AutoSpriteSize` | `WriteParticlesToGridBasic.UseSpriteSize` | 是否用精灵尺寸当笔刷半径 |

**死参数**：

| 参数 | 状态 |
|---|---|
| `User.ProjectileDirection` | **在整张图里从未被读取** —— 完全惰性。宿主喂它不会有任何效果 |
| `User.DepthScale` / `User.VelocityScale` / `User.ClampVelocity` | 本次审计未在图里找到读取点（可能由 `Set2DVelocityColor` 消费，但那条路径不参与本次写入位置） |

**结论**：宿主能驱动的量里，只有 `WorldGridExtents` / `ParticleScale` / `GradientScale` /
`AutoSpriteSize` 真正影响写入，而它们全都只改**覆盖范围与笔刷大小**，不改**位置**。
**没有任何一个用户参数能移动写入位置** —— 这就是为什么第 5 节那 9 条通道全部失败。

---

## 6. 已交付（已编译、已实测、每轮复验）

### 6.1 面板空间模块 `/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace`

`ForkWriteParticlesToGridBasic()` 复制原模块，把 `ViewRayToEmitterPlane_Static.EmitterLocation`
的连线改到写进 `Local.Module.ParticleWorldPosition` 的值。编译产物逐行比对确认：

```hlsl
..._ViewRayToEmitterPlane_Static_Emitter_Func_(Result2, Vector_IfResult, WorldToUnit, Result4, ...);
//                                                         ↑ In_EmitterLocation = 粒子世界位置
// 原版：In_EmitterLocation = Context...Local.WriteParticlesToGridBasic.OwnerPosition
```

本轮复验：`coverage 0.22%`、重心 `(0.5161, 0.4292)` —— 仍然正常写入。

### 6.2 面板空间系统 `/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace`

以 `NS_Bonfire1` 为底座（它才是能写入的），写模块调用指向 fork 版。

### 6.3 关键修复：重定向只能换脚本，不能删节点

| 做法 | 结果 |
|---|---|
| 只改 `FunctionScript` + `PostEditChange()`（保留节点 GUID） | ✅ **写进去了** |
| 删节点 + `AddScriptModuleToStack()` 重建 | ❌ 输入覆盖全丢，**编辑器崩** |

模块输入覆盖按**节点 GUID** 存储。**这是从 0 输出救回来的关键。**

### 6.4 两个结构性发现

- **写入者发射器是 `CompletelyEmpty`**，它**完全没有粒子模块** —— 纯网格写入器，
  粒子经 `AttributeReader` 这个 Data Interface 从别处读。
- 有 `InitializeParticle` 的是 `HiddenParticlesUsedAsNinjaInput` 和 `VisualizedParticles`。

### 6.5 测试宿主 `AAscendFluidWriterTestActor`

Ninja 采集系统**不是自包含的**：12 个用户参数全要宿主提供，缺一个就静默不写。
控制台命令 `ascend.FluidWriter.Spawn <systemPath> [x y z]`。
脚本动作：`spawn`/`move`/`shift`/`extents`/`offset`/`read`/`begin`/`end`。

### 6.6 顺带修好的编译错误

`AscendEnemyCharacter.cpp:175` —— 局部变量 `Controller` 遮蔽类成员（C4458，
`-WarningsAsErrors` 直接失败）。已改名 `HitReactionLayer`。**这个错误在本次会话之前就在。**

## 7. 下一步（明确、不重复试错）

## 7.1 唯一剩下的手工步骤（已按第 18 轮结论重写，约 3 分钟）

**目标：把 `HiddenParticlesUsedAsNinjaInput_0` 里 `Initialize Particle` 的 `Position Offset`
从"常量"改成"链到 User 参数"，这样游戏才能每帧喂投射物的世界坐标。**

打开 `/Game/FluidNinjaLive/PanelSpace/NS_Bonfire1_PanelSpace`（或直接用你的 `NS_Bonfire1`），
选中发射器 **`HiddenParticlesUsedAsNinjaInput_0`** → **Particle Spawn** 阶段 → 选中 **`Initialize Particle`** 模块：

1. 把 **`Use Position Offset`** 勾上（`true`）。
   —— 这个开关是 bool，程序化那条路写不了（现有的写入函数写死了 Vec3），所以必须手工。
2. 此时 `Position Offset` 输入才会出现。点它右边的下拉 →
   **`Link to Parameter`** → 新建/选择 **`User.ProjectilePosition`**（Vector）。
3. 同样把 **`SkeletalMeshLocation`** 的 **`Sampled Position Offset`** 也链到 `User.ProjectilePosition`
   （这一条 §18 实测单独也能推动写入位置）。
4. 保存。

**然后在游戏里每帧喂：** `NiagaraComponent->SetVariableVec3(TEXT("ProjectilePosition"), 投射物世界坐标 − 面板组件世界坐标)`，
并把 `WorldGridExtents` 设成能覆盖活动区域的值。

### 7.1.0 为什么是这一步（本轮实测依据）

- 写入位置 = `0.5 + (P − O)/Extents`，**P 就是粒子位置**，已定量验证（见文档开头表格）。
- 上述两个输入是**唯一**实测能推动写入位置的模块输入：
  写 `offset (0,1200,0)` + `extents 4000` ⇒ 重心 U 从 0.516 变到 **0.2045**（预测 −0.30，实测 −0.31）。
- **`Extents` 必须够大**：`Extents=1000` 时喂 3000 cm 偏移 ⇒ UV=3.5 出界 ⇒ **完全不写入**（实测 total=0）。
  即 RT 的 256 像素要覆盖 `Extents` 那么大的世界范围，`Extents=4000` ⇒ 约 15.6 cm/像素。

### 7.1.0.1 不要在这几个方向上再花时间（全部实测否证）

| 手段 | 实测结果 |
|---|---|
| **运行时覆盖 `Constants.*` 名字**（`Constants.HiddenParticlesUsedAsNinjaInput.InitializeParticle.Position Offset` / `…SkeletalMeshLocation.Sampled Position Offset`，在**真实角色**上设 (0,300,0)） | **ΔU ≈ 0.00**（预期 −0.30）⇒ **rapid iteration 常量编译时已烘焙，运行时改不了**（这也解释了为何 `SetModuleInputOnSystem` 必须触发 `RequestCompile` 才生效） |
| 移动 Niagara 组件（世界/相对） | UV **完全不变**（写入是组件相对量） |
| 改 `User.WorldGridExtents`（`P−O=0` 时） | UV **完全不变**（只是这个特例，不是通道无效） |
| 改 `User.ProjectileDirection`（0 vs 8000） | **逐位一致**，无效。它驱动的是注入流体的**速度**（`Set2DVelocityColor`），不是位置 |
| 改 `VisualizedParticles_2` 的 `Sphere Radius` | 无效（它不参与写入） |
| 改 `User.ParticleScale/GradientScale/NumCells*` | 只改笔刷大小/覆盖率，不改位置 |
| 旋转组件 | V 会变（0.43↔0.53），但只影响 V、非单调 ⇒ 是调节旋钮不是平移通道 |
| C++ 建"参数→模块输入"连接 | **五次崩溃**，见 §7.1.1 |

### 7.1.0.2 真实角色环境的 ground truth（第 18 轮实测）

PIE 里跑起来后的实际场景（这是**唯一有意义**的测量环境，空场景测量会误导）：

| 组件 | 资产 | 世界位置 | 状态 |
|---|---|---|---|
| `BP_AscendPlayerCharacter_C_0` → **`Niagara`** | **`NS_Bonfire1`** | (440, 1020, 198.3) | **active** |
| `BP_AscendPlayerCharacter_C_0` → `CharacterMesh0` | **`SKM_Manny_Simple`** | — | — |
| `BP_AscendPlayerCharacter_C_0` → `NiagaraBasedPainter` | `NS_Painter_v2_Line` | — | active |
| `NiagaraActor_…` | **`NS_Bonfire`** | **(2090, 2250, 230)** | active（**关卡里的篝火道具**，不是角色的） |

**角色身上的真实写入（直接读 `RT_Bonfire`）**：

```
total 34.3~44.4, 覆盖率 0.24%~0.35%, 峰值 1.0
重心 (0.5085~0.5147, 0.4975~0.5009)
最热 4 格: r4c4 36.9%, r3c3 22.1%, r3c4 21.5%, r4c3 19.5%   ← 紧凑一团，紧贴网格中心
```

**⇒ 这才是"位置是以自己为中心的"的直接证据。** 写入是贴着网格中心的一小团，
与角色/面板在世界里的位置无关（世界位置被 §0 的组件相对性抵消掉了）。

角色组件上的参数实测值：`WorldGridExtents = (1000, 1000)`、**`ProjectileDirection = (1, 1, 1)`**
（说明游戏代码**已经在喂** `ProjectileDirection`，目前是个占位常量）。

### ~~7.1 旧版手工步骤（已作废）~~

~~在 Niagara 编辑器里打开 `/Game/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace`：~~

~~1. 在参数面板加一个 **Vector** 用户参数 `User.BonfireWorldPos`。
2. 回到图里，找到给 `LOCAL.ParticleWorldPosition` 赋值的那个 **Map Set** 节点。
3. 把它当前的来源（一个 **If** 节点的 `Vector` 输出）断开，
   改接成 **`User.BonfireWorldPos`** 的 getter（拖一个 Map Get 出来选该参数）。
4. 保存。~~

> ⚠️ **旧版作废原因**：它改的是**写入模块**的投影射线起点。实测（fork 版
> `..._Emitter_Func_(Result2, Vector_IfResult, ...)`）证明这么改**写入位置几乎不变**
> （18.03/(0.5157,0.4324) vs 未改的 16.2/(0.5161,0.4300)）。
> **正确的注入点是粒子的位置（`HiddenParticlesUsedAsNinjaInput_0`），不是写入模块。**

~~5. 同样把 `In_PlaneNormal`（现在也来自 `OwnerPosition`）换成一个**与组件无关**的量 ——
   建议再加一个 `User.PanelNormal`（Vector），或直接用固定的世界朝向。~~
~~6. 保存后跑 `python Scripts/RunEditorPython.py Scripts/BonfireInstrument.py`
   （动作文件 `Saved/BonfireInstr.txt` 写 `spawn <system> <x y z>` + `read`），
   确认换不同世界坐标 spawn 时**重心真的跟着动**。~~

### 7.1.1 ⚠️ 定论：不要再用 C++ 改 Niagara 图（五连崩溃，已彻底否证）

**五种程序化改图的方式全部让编辑器崩溃**，实测记录如下：

| 方式 | 结果 |
|---|---|
| `GetOrCreateStackFunctionInputOverridePin()` 配**编造的输入名**（模块图） | ❌ 编辑器立即崩 |
| `DuplicateObject` 现有 getter + `AllocateDefaultPins()` + 改 `PinName` | ⚠️ 克隆与重定向都成功、也存盘了，但**重启后编译时崩**在 `NiagaraEditor.dll!BuildTraversalHe...` |
| 同上 API 配**真实存在的输入**（`Grid2D_CreateUnitToWorldTransform.Offset`） | ❌ 编辑器直接崩 |
| 同上 + **守卫跳过 module/function 图** | ❌ **仍然崩** |
| 同上，换 **`WriteParticlesToGridBasic.WorldGridExtents`**（另一个真实输入） | ❌ **仍然崩**（第 5 次，同一行） |

**结论（定论）：在当前引擎版本上，`GetOrCreateStackFunctionInputOverridePin()` 一调用就崩，
与输入名、图类型、守卫都无关。通过 C++ 建立"参数 → 模块输入"的连接是不可行的。**

### 7.1.1.1 唯一安全的 C++ 图操作：纯连线重定向

`ForkWriteParticlesToGridBasic()` 用的是**纯 pin 重定向**（`BreakAllPinLinks` + `MakeLinkTo`），
**不创建任何节点** —— 这一条**实测安全、可反复使用**（fork 已稳定工作 15 轮）。

本轮又加了 `RepointWritePositionToGetter()`（同样只改连线）。
但查遍模块图里 38 个 getter 后**发现没有可用的目标**：

```
Engine.Owner.Position          ← 组件相对，无外部控制
Module.*                        ← 模块输入（栈内动态引脚，Link 会崩）
Local.Module.*                  ← 本模块内部变量
Emitter.LocalSpace / Engine.Owner.SystemLocalToWorldNoScale
```

**没有一个 getter 能提供外部世界坐标** —— 所以纯连线这条路虽然安全，但没有终点。

**唯一安全做法：在 Niagara 编辑器 UI 里手工操作**（新建一个 Map Get）。

### 7.1.1.2 也查过 Python 侧：同样没有可用的改图入口（第 17 轮定论）

C++ 连续崩溃后，本轮把 Python 暴露的 Niagara 类全枚举了一遍，结论是**没有绕路**：

| Python 类 | 状态 |
|---|---|
| `NiagaraEditorLibrary` / `NiagaraEditorUtilities` / `NiagaraStackGraphUtilities` | **Python 里根本不存在**（不是没导出方法，是类没有） |
| `unreal.NiagaraPythonEmitter`（`get_module` / `get_modules` / `has_module` / `get_properties`） | 类存在，但**只被 Cascade→Niagara 升级流程与 `UpgradeNiagaraScriptResults` 实例化**（`NiagaraEditorUtilities.cpp:3875,3921`、`UpgradeNiagaraScriptResults.cpp:378`）。活着的 emitter 拿不到：`Ne_ParticleCaptureBasic.get_python_emitter` 与 `.python_emitter` **都抛 `AttributeError`** |
| `NiagaraEmitter` | 不暴露任何 python/module 方法 |
| `NiagaraScript` | 只暴露 `module_usage_bitmask` |
| `unreal.NiagaraClipboardEditorScriptingUtilities`（`create_linked_value_input` / `create_vec3_local_value_input` / `try_get_input_by_name`） | 有，但只服务于**剪贴板**与**升级结果**对象 |
| `UUpgradeNiagaraScriptResults::SetLinkedInput(InputName, Value)` / `SetNewInput(InputName, Value)` / `GetNewInput(Name)` | 签名确实存在（`UpgradeNiagaraScriptResults.h:147/150/156`），**但那是"脚本版本升级"通道的对象**，正常编辑期无法为活 emitter 取到实例 |

**结论：C++ 和 Python 两条程序化路径都堵死了。**
`"参数 → 模块输入"`这条连接**只能由人**在 Niagara 编辑器 UI 里建（§7.1 的四步）。

### 7.1.2 坏资产的恢复手册（实测有效）

一旦某个模块/系统让 Niagara 编译器崩溃，**编辑器会在每次启动加载它时反复崩**，
连"删掉重来"的脚本都跑不起来。恢复步骤：

```powershell
# 1. 确认编辑器已退出（不要强制结束含未保存工作的编辑器）
Get-Process -Name 'UnrealEditor*'
# 2. 直接从磁盘删掉坏的 .uasset
Remove-Item 'Content/FluidNinjaLive/PanelSpace/WriteParticlesToGridBasic_PanelSpace.uasset' -Force
# 3. 启动编辑器
# 4. 重跑构建脚本，从原版模块重建
python Scripts/RunEditorPython.py Scripts/BuildPanelSpaceSystem.py
```

**恢复验证**：`coverage 0.24%`、重心 `(0.5161, 0.4306)`、spread=0 —— 与基准完全一致。

### 7.1.3 交付资产的健壮性

经历 4 次编辑器崩溃后复验：fork 模块与系统**均完好**，
`coverage 0.23%`、重心 `(0.5161, 0.4289)`、spread=0 —— 稳定写入。
（本轮的崩溃都发生在**编辑操作期间**，且都在存盘之后，未损坏已交付资产。）

### 7.2 先修测量仪器（避免再被噪声骗）

- 每次测量前 `spawn` 全新实例，等 **15 秒**；
- 同配置**连读 3 次**，一致才采信；
- 报告 **B 总量 + 重心 + 覆盖率** 三个量；
- A/B 先用**极大差异**（offset 0 vs 100000）确认有无响应，再细调。

### 7.3 立刻可用的兜底

~~只要求"出现在正确的地方"而非"跟随"时：把承载 `NS_Bonfire` 的 Niagara 组件放到你想要
火焰出现的位置。~~

**这条本轮已被否证**（见第 0 节）：移动组件 600 cm，UV 完全不变。
写入位置是组件相对量，与组件在世界里的位置无关。

## 8. 判读测量结果（重要）

| 通道 | 含义 | 判读 |
|---|---|---|
| R, G | 速度，**偏置编码** `v*0.5+0.5` | 零速度时恒 0.5；全屏均匀 ⇒ **无信息，别用** |
| B | density | **唯一可靠信号** |
| A | 累积写入的 alpha | 有信息但稀疏 |

- 看 B 的 `coverage`：局部光斑 0.2%~7%；coverage≈1 且数值均匀 ⇒ 是底座不是写入。
- **刚 spawn / 刚改参数后头几帧重心会漂移，必须等 10~15 秒再读。**

## 9. 环境状态

- 用户资产 `NS_Bonfire1.uasset` **原封未动**（2026/9/19 22:59:45）。
- ⚠️ `NS_Bonfire.uasset` 的时间戳变成了 **2026/9/20 13:53:47**（今天）。**我不确定是不是我造成的** ——
  我在流程里跑过"全部保存"，而那时它可能已经是脏的（用户编辑器里打开过）。
  当前内存里两个资产都是 `dirty=False`，内容我**从未主动编辑**。
  **这一条如实记录、未做验证，请你确认是否符合预期。**
- 共享引擎资产 `WriteParticlesToGridBasic.uasset` / `NE_ParticleCaptureBasic.uasset`
  仍是 **2025/6/20 原始时间戳** —— 012 那批系统都在共用，没被牵连。
- `DevelopmentMap` 干净；编译 `Result: Succeeded`；`CheckBonfireDirty.py` 报告
  6 个相关资产**全部 `dirty=False`**（PIE 已正常结束，无残留 actor）。
- 交付资产：`PanelSpace/WriteParticlesToGridBasic_PanelSpace.uasset`（182397 字节）、
  `PanelSpace/NS_Bonfire1_PanelSpace.uasset`（1802280 字节）。经历 5 次崩溃后均完整可用。

### 新增的可复用工具

| 脚本 | 用途 |
|---|---|
| `BonfireInstrument.py` | **可靠测量仪器**：重建实例 + 等 16 秒 + 连读 3 次要求完全一致，报告 B 总量/重心/覆盖率。后续所有实验都该用它，别再被瞬态噪声骗 |
| `CheckBonfireDirty.py` | 查脏包状态（纯读），确认存盘干净、PIE 无残留 |
| `InspectForkModuleDetail.py` | 细看 fork 模块里 `ParticleWorldPosition` 的赋值点与上游 |
| `DriveWritePosition.py` | 建 getter / 重定向注入点（getter 需手工建，见 7.1） |
| `SweepOffsetEmitters.py` | 逐个发射器扫驱动通道 |

## 10. 复现命令

```powershell
python Scripts/RunEditorPython.py Scripts/BuildPanelSpaceSystem.py    # 建面板空间模块+系统
python Scripts/RunEditorPython.py Scripts/DriveWritePosition.py        # getter/重定向（getter 需手工建）
python Scripts/RunEditorPython.py Scripts/SweepOffsetEmitters.py       # 逐个发射器扫
python Scripts/RunEditorPython.py Scripts/CompareBonfireWriters.py     # PIE 对拍
python Scripts/RunEditorPython.py Scripts/InspectForkModuleDetail.py   # 细看 fork 模块的赋值点
python Scripts/RunEditorPython.py Scripts/InspectNiagaraGraph.py       # 导出 Niagara 图找引脚
```
