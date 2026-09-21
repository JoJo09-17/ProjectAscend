# FluidNinja 流体系统总览

阅读日期：本次会话。依据：`Plugins/FluidNinjaCpp` 源码实读、`Content/FluidNinjaLive` 资产内省、编辑器 Python 只读查询。
性质：**架构通读与现状核对**。本文不冒充实机验收；涉及视觉手感、性能数字的结论一律未实测。

相关文档：[集成记录](FluidNinjaIntegration.md)、[预设 DA](FluidNinjaDataAssets.md)、[编辑器预览](FluidNinjaEditorPreview.md)、[水体 2D](FluidNinjaWater2D.md)、[优化待办](FluidNinjaOptimizationBacklog.md)。

---

## 1. 一句话概括

FluidNinja Live 不是 C++ 解算器，而是**用材质在 RenderTarget 上跑 GPU 流体**：引擎每帧只负责"收集碰撞/骨骼/鼠标 → 打成笔刷 → 发一串全屏 Draw 调用 → 把结果纹理喂给输出材质"。
C++ 移植版（`FluidNinjaCpp`，6,497 行，其中约 2,900 行是参数契约）是**原蓝图的忠实驱动层**，物理全在 `Content/FluidNinjaLive/Core/FluidSim` 的 6 个材质里。

判断依据：`UFluidNinjaOriginalComponentParameters` 每个字段都带 `meta=(NinjaOriginalName="原蓝图变量名")`，并把作者原版 tooltip 原文保留；参数默认值用 `ExportText` 字符串批量还原。因此 C++ 侧几乎是一份可追溯的"原系统参数契约"。

**本地版本**：LIVE-1 的 **1.9.54.x（LIVE19 线）**。依据：`NinjaLiveComponent.uasset` 内含 `Live19`(×24)、`1.9.54.4`、`1.9.54.3`、`1.9.53.3`、`1.9.53.0` 版本串；教程地图名为 `NinjaLive_Level00_LIVE19`、`NinjaLive_Level02A_KeySettings_LIVE19`、`NinjaLive_Level30A_VolumeSmoke_LIVE19` 等；内容包同时保留 LIVE17/18 时代的旧地图与 UseCase，因此**不能只看地图名判断某条特性属于哪一代**。

---

## 2. 资产与代码地图

### 原版蓝图（对照用，保留未改）

| 资产 | 实际类型 | 角色 |
|---|---|---|
| `NinjaLive` | Blueprint（`NinjaLive_C`） | 容器 Actor：装配组件、激活体积、重叠收集 |
| `NinjaLiveComponent` | Blueprint（`NinjaLiveComponent_C`） | 主模拟组件（11.9 MB，全系统逻辑所在） |
| `NinjaLive_PresetManager` | Blueprint（`NinjaLive_PresetManager_C`） | 预设分发：读取 DataTable 行 |
| `NinjaLive_MemoryPoolManager` | Blueprint（`NinjaLive_MemoryPoolManager_C`） | 全局模拟容器容量与内存回收 |
| `NinjaLive_Utilities` | Blueprint（`NinjaLive_Utilities_C`） | 工具函数库 |
| `NinjaLive_InterfaceController` | Blueprint（`NinjaLive_InterfaceController_C`） | 输入反馈/笔刷强度的跨容器接口 |
| `NinjaLiveTraceMesh` | **StaticMesh**（不是蓝图） | 平面追踪网格：既显示输出材质，又用于把 3D 碰撞投影到 2D 模拟 UV |
| `Core/NinjaLiveInterface` | **Blueprint Interface**（`BPTYPE_Interface`） | 对外解耦点：函数 `LiveActivation` / `LiveFluidParams`，参数 `BrushSize`、`FadeTimeOfBrush`、`FadeTimeOfCanvas`、`Velocity`、`FiBData`。外部系统实现它即可接收模拟状态，**不必直接引用 `NinjaLiveComponent`** |

> 蓝图内部图表结构无法通过 UE 5.5 Python 读取（`ParentClass` / `NewVariables` 在绑定中被标为 protected）。上表职责依据资产类型、生成类名、以及参数契约里保留的 `AutoConnectToMemoryPool_IF_Found`、`MemPoolManagerDetected`、`PoolManagerOverridesLocalSettings`、`SelfService_IF_PoolEmpty`、`MemConsumption`、`IgnoreInterfaceCommands`、`InputFeedbackInterface`、`BrushStrengthTemp2` 等原蓝图变量名确认；更细的图表级实现未逐一核对。

### C++ 移植版

| 类 | 基类 | 职责 |
|---|---|---|
| `UFluidNinjaOriginalComponentParameters` | `UActorComponent`（Abstract） | 参数契约（约 380 个 UPROPERTY + 默认值 + 元数据），无行为 |
| `AFluidNinjaOriginalActorParameters` | `AActor`（Abstract） | Actor 级参数契约：激活体积、重叠/骨骼过滤 |
| `UFluidNinjaCppComponent` | 上者 | 主模拟组件：初始化、调度、注入缓冲、RT/MID、输出绑定 |
| `AFluidNinjaCppActor` | 上者 | 标准容器 Actor：输入采集（鼠标/触摸/重叠/骨骼） |
| `UFluidNinjaPresetAsset` | `UDataAsset` | 类型化预设（33 数值 + 2 纹理 + 迁移溯源） |
| `UFluidNinjaWaterPreset` / `FFluidNinjaWaterGrid` / `UFluidNinjaWaterSimulation` | DA / struct / UObject | 侧视 2D 水体的 CPU 求解与展示 |
| `UFluidNinjaCppVolumeSmokeComponent` | `UActorComponent` | 体积烟/雾接收端 |
| `AFluidNinjaComparisonRig` | `AActor` | 对照台架（原版 vs C++ 同相位对比） |

行为代码按实现文件拆为：`FluidNinjaCppCore.cpp`（GPU pass 编排）、`FluidNinjaCppMaterials.cpp`（MID/输出/标签驱动）、`FluidNinjaCppPainter.cpp`（Painter v2）、`FluidNinjaCppWorldMotion.cpp`（量化器/世界偏移/模拟速度）、`FluidNinjaEditorPreview.cpp`（仅编辑器）。

---

## 3. 数据流总览

```
 世界输入                                    GPU（材质 + RenderTarget）
 ─────────                                   ──────────────────────────
 鼠标/触摸 ──┐
 重叠物体 ──┤   TraceMesh 射线 + FindCollisionUV      ┌─ RT_Painter ─┐
 骨骼点   ──┼──►  UV + 半径 + 密度 + 速度  ──► Painter ┤              │
 输入材质 ──┤                                          └──────────────┘
 场景捕获 ──┤                                                 │
 MediaTexture┘                                                ▼
                                       RT_Composite ◄── M_CompositeAndGradient
                                            │            （合成 + 减去上一帧压力梯度）
                            ┌───────────────┴───────────────┐
                            ▼                               ▼
                    M_Advection → RT_Advection      MI_Output → RT_Output
                            │                               │
                            ▼                               ▼
                    M_Divergence → RT_PressureDivergence  输出材质 / Niagara /
                            │                              MPC / 体积烟雾
                            ▼
              ┌─── 压力 Jacobi 迭代 × N ───┐
              │ MI_PressureCycle1 → ...Temp │
              │ MI_PressureCycle2 → 回写     │
              └─────────────────────────────┘
```

---

## 4. 渲染目标

默认 `RenderTargetsList`：
`RT_Composite, RT_Advection, RT_Painter, RT_PressureDivergence, RT_PressureDivergenceTemp, RT_DensityInputMaterial, RT_Output`

| 名称 | 格式（`SimPrecision` = 16 bit 时） | 创建条件 |
|---|---|---|
| `RT_Composite` | `RTF_RGBA16f`（32 bit → `RGBA32f`） | 总是（SimplePainter 仅双缓冲时） |
| `RT_Advection` | 同上 | 非 SimplePainter |
| `RT_Painter` | 同上；SimplePainter + `Force8bitSimplePainterBuffers` → `RGBA8` | 总是 |
| `RT_PressureDivergence` | `RTF_RG16f`／`RG32f`（双通道：压力+散度） | 非 SimplePainter |
| `RT_PressureDivergenceTemp` | 同上 | 非 SimplePainter |
| `RT_DensityInputMaterial` | `RTF_R16f`（`RGB_InputMaterial` → RGBA） | 有 `InputMaterials` 或 `InputSceneCaptureCamera` |
| `RT_Output` | `RGBA16f`；`Force8bitOutputBuffer` → `RGBA8`；`Force2xResolutionOutputBuffer` 宽高 ×2 | **仅当** `Make1stOutputAvailableFor2ndOutput` 或 `...ForNiagara` |

公共属性：`ClearColor = Black`、`AddressX/Y = SimAreaClamp ? TA_Clamp : TA_Wrap`、`TF_Bilinear`、无 Mip、`InitAutoFormat(ResolutionX, ResolutionY)`（默认 256×256）、`HalfResPressureAndDivergenceBuffers` 时压力/散度缓冲各减半。

> RT 是**按名字符串**查找的软契约（`FindRenderTarget`）。找不到就返回 nullptr，`Draw()`/`Bind()` 静默跳过。自行改写 `RenderTargetsList` 极易造成"某个 pass 悄悄不执行"。

---

## 5. 每帧算序（系统的心脏）

`UFluidNinjaCppComponent::CoreFluidsimOPs()`（79 行）定义了整条 GPU 链。`Draw(MID, RT名)` 就是 `UKismetRenderingLibrary::DrawMaterialToRenderTarget`。

1. SimplePainter 时给画笔写 `VeloMult`。
2. `UseInputMaterials` → 输入材质画进 `RT_DensityInputMaterial`。
3. 广播 `WorldSpaceOffset`，按需把 TraceMesh / InteractionVolume 挪到 `TraceMeshPos`。
4. 给输出 MID 写 `TraceMeshPos`（LWC 时另加 `TraceMeshPosDouble`）、写 MPC、写 Niagara。
5. 双缓冲世界偏移：`RT_Painter → RT_Composite → 回 RT_Painter`（内容互换）。
6. **`MI_CompositeAndGradient → RT_Composite`**：合成笔刷输入，并减去**上一帧**的压力梯度。
7. `Make1stOutputAvailable*` → `MI_Output → RT_Output`。
8. `MI_Advection → RT_Advection`（半拉格朗日平流）。
9. `MI_Divergence → RT_PressureDivergence`（求散度）。
10. 压力循环：`SingleIterationFlag` 仅末次为 1 → `MI_PressureCycle1 → ...Temp` → 回写 `RT_PressureDivergence`。

关键性质：**合成刻意使用上一帧的平流/压力结果**（源码注释明示），即输入到输出存在一帧延迟，这是原作者的设计而非缺陷。优化待办里的"同相位采样"正是针对这一点。

### 与官方数据流图的对照

作者在 `Help.uasset`（教程蓝图）里给出过官方数据流图，其结构与上面的算序完全对应：

- 图例：**红 = 材质，蓝 = 处理器 RenderTarget，紫 = 输入 RenderTarget**，输出端"任意 RT 都可被使用"。
- `DENSITY CYCLE` → Collision Buffer RT → **Collision Painter** → **Composite Density** → **Density Advection** → Density RT ↔ Density Temp RT
- `VELOCITY CYCLE` → **Composite Velocity** → **Velocity Advection** → Velocity Temp1 / Temp2 RT
- `PRESSURE SUBCYCLE` → **Divergence** → Divergence RT → **Pressure 1** → Pressure1 RT → **Pressure 2** → Pressure2 RT → **Gradient**

官方给出的缓冲预算：**1 张四通道（RGBA，给 CollisionPainter）、5 张单通道（R，给密度与标量场）、2 张双通道（RG，给矢量场），全部 16 bit** —— 与本地 `MI_Float` 的 `SimPrecision` 默认 16 bit、压力/散度用 `RG16f` 双通道完全吻合。

压力解算是**两级交错 Jacobi**：`MI_Pressure_Solver1` 与 `MI_Pressure_Solver2_Step1`(红) / `_Step2`(绿)，后者的加速靠 `MF_SeparableMultiKernelDiffusion`（可分离多核扩散）。这解释了 C++ 侧的默认值组合：`UsePressureSolver1__DefaultIs2_ = false`（默认走 Solver2）、`PressureSolver2_MaxIterations = 1` 对比 `PressureSolver1_MaxIterations = 5` —— Solver2 一次 pass 对能顶 Solver1 的多次迭代。

> 官方图与缓冲预算引自 `Help.uasset` 的公开蓝图文本转储（blueprintUE）与官方文档，属于**外部来源**；本地素材只用于交叉验证材质名与 RT 格式，未逐条复现该图。

### `Speed`（SimSpeed）是作者自认的"假方法"

这是理解"加速"代价的关键，官方参数参考页原文：

> "Technically, we are changing how information is being propagated in the sim space by changing the distance of 'neighbor sampling' for each simulation texel. Larger SimSpeed value results larger sampling distance, so changes propagate faster - but we also lose spatial fidelity... **This is a faux method. The true method would be performing more or less simulation cycles, doing subframe calculations. Ninja does not support the true method.**"

即：加速**不是多算几步**，而是**放大平流的采样步长** —— 快，但会糊。

这直接解释了本地 C++ 的实现：`TexelSizeMult` 被写进 `MI_Advection` / `MI_Divergence` / `MI_PressureCycle1/2` / `MI_CompositeAndGradient`（`FluidNinjaCppMaterials.cpp`），而 `ApplyDelayedSimulationSpeed()` 里

```
TexelSizeMult = Speed × max((MaxSamplingFPS / SamplingFPS) × 0.5, 1)
```

——正是用同一个旋钮同时表达"模拟速度"和"降采样后的步长补偿"。改这个值会在**速度**和**空间保真度**之间同时移动，不存在只调速不掉细节的选项。

---

## 6. 输入方式

| 方式 | 入口 | 关键点 |
|---|---|---|
| 鼠标 / 触摸 | `AFluidNinjaCppActor::GatherSimulationInputs` | `GetHitResultUnderCursor/FingerByChannel` → 命中必须就是 TraceMesh → 重做射线 → `FindCollisionUV`（不能用 XY 边界假设，旋转/翻转 UV 会错） |
| 重叠物体 | 同上 | 按对象类型/骨骼名过滤；骨骼名两者都空 = **追踪全部骨骼**（头文件警告性能极差） |
| 角色自身骨骼 | `UFluidNinjaCppComponent::GatherOwnerInputs` | 只追踪 `ContinuousInteractionBoneNamesExact` 里**明确列出**的骨骼；不填就完全不动 |
| 世界点注入 | `InjectWorldPoint` / `InjectTrackedWorldPoint` | 世界坐标 → TraceMesh 局部空间 → UV；速度乘 `0.0005` 后按 `BrushVelocityClamp` 钳制 |
| 输入材质 / RT / 场景捕获 / Media | `InputMaterials` + `UseRenderTargetAsInput` + `InputSceneCaptureCamera` + `InputMediaPlayer` | 走 `RT_DensityInputMaterial` 进入合成 |
| Painter v1 | `PaintInputs` | **每条注入一次全屏 Draw** 到 `RT_Painter` |
| Painter v2（默认路径） | `UpdatePainterV2` + `NS_Painter_v2_Dot/Line` | 把位置/上一位置/速度/笔刷尺寸打成 Niagara 数组，由 Niagara 一次性写 `RT_Painter`，并有回读反馈（`User.PaintbufferInput`）。零笔刷时仍补一个空粒子以维持反馈阶段 |

常用坐标换算常量（原蓝图遗留，改动会直接破坏手感）：世界位移 → UV 偏移 = `Delta / (100 × Scale)`，`SimScale` 刻意取 `(Scale.X, Scale.Y, Scale.X)`；`VeloOffsetY` 取负以匹配 UV 的 y 向下。

---

## 7. 输出方式

- **三级输出材质槽**：`OutputMaterials` / `SecondaryOutputMaterials` / `TertiaryOutputMaterials` + 各自的 `*Selected` 索引。每个 MID 会拿到 `DensityBuffer`/`VelocityBuffer`/`VelocityDensityBuffer`/`VelocityDensityMap`/`CloudVelocity`/`CloudDensity`（打包缓冲）、`PressureBuffer`、`DivergenceBuffer`、`PaintBuffer`、`TraceMeshPos`、`TraceMeshSize`。
- **TraceMesh 本体**：默认贴 `MI_Output`；`TraceMeshInvisible` 或 `DisableComponent` 时换 `NullMaterial` / `InactiveGrayMaterial`。
- **标签驱动**：`Apply1st/2nd/3rdOutMatToActorsWithTag` + `...ToComponentsWithTag` → 给目标 Actor 的所有 PrimitiveComponent 设材质，并额外设 `UVolumetricCloudComponent`。
- **Niagara**：`FeedTaggedActorNiagaraComponent` 标签 → 注入 `NinjaVelocityDensityBuffer`、`NinjaOutputBuffer`、`NinjaPressureDivergenceBuffer` 及对应 `User.*Raw` 变量。迁移时出现的 `NinjaVelocityDensityBuffer/NinjaPressureDivergenceBuffer` 参数名未找到告警，来源就是这条链。
- **Material Parameter Collection**：`SetInternalParamsToMaterialParamCollection` 写 `TraceMeshPos`/`TraceMeshSize`。
- **体积烟雾**：`UFluidNinjaCppVolumeSmokeComponent` 接收输出，可自动创建 `VolumeDepthSlicer` 平面并按 `TraceMeshSize` 反推世界缩放。
  内容侧的 `Volumetrics/` 与 `Volumetrics_v2/` 是独立的一大块：**体积不是靠 UE 原生 Volumetric Fog，而是在材质里做 Raymarching**（核心是 `MF_VolumeGeneric_CoreFunction`，材质函数图约 550 KB），把 2D 密度场沿视线积分成体积感；外壳网格用 `SM_InvertedBox` / `SM_CameraPlane`。火焰观感靠 `blackbody`（黑体色温）与 `BoostEmissiveAtDark`；体积本身不投影，地面阴影用 Decal 伪造（`MI_DECAL_FakeshadowForVolume_*`）。同时它**也能驱动 UE 原生体积云/雾与 Niagara**（`M_NinjaOutput_*` + Niagara 变量注入）。
- **拿中间场直接做效果是一等公民**：`Instance_Buffers/` 下每个缓冲都有可视化材质，不只是调试手段 —— 例如 `MI_Swimmers_RefractionFromDivergence_v1/2/3` 用**散度场**做折射扰动、`MI_Swimmers_RefractionFromPressure_v1` 用**压力场**做折射。输出材质能拿到 `PressureBuffer`/`DivergenceBuffer`/`PaintBuffer`，就是为这类做法准备的。
- **光线步进光照**：`EnableRayMarching` 时写 `LightingDirection`/`LightingPosition`/`LightSource`/`AttenuationExponent`；`Facing` 刻意使用**上一个采样**的值。

---

## 8. 参数与预设

### 预设资产

`UFluidNinjaPresetAsset`（UDataAsset）：33 个 `double`，分组 **Brush / Velocity / Density / Simulation**，加 `EraserMode`(bool)、`MetaData`(多行文本)、`DensityTexture`/`VelocityTexture`、`AdditionalValues`（未识别的遗留行）、以及迁移溯源 `SourceTablePath`/`SourceDirectory`/`OriginalRows`（纯字符串，不产生资产硬引用）。

| 分组 | 参数 |
|---|---|
| Brush | `BrushSize` `BrushStrength` `BrushHardness` `BrushPuncture` `BrushNoise` `BrushRnd` |
| Velocity | `VeloStrength` `VeloOffsetX/Y` `VeloRotate` `VeloAmpNoise` `VeloDirNoise` `VeloFromBrushMotion` `VeloFromSimAreaMotion` `VeloDirNoiseSize/Speed` `VeloInputTile` `VeloInputOffsetSpeed` |
| Density | `DensityTxtMult` `DensityTxtScale` `DensityTxtOffsetX/Y` `DensityInputNoiseAmp/Offset/Tile` |
| Simulation | `Speed` `InputFeedback` `FlowFeedback` `Divergence` `SimEdgeBouncyness` `FadeDensityAtSimEdge` `EdgeMaskWidth` `OffsetFromSimAreaMotion` |

### 加载与优先级

`DefaultPresetAsset`（DA，优先）→ `DefaultPreset`（DT，遗留兼容）→ 兜底加载 `DA_NinjaLive_Default`。
预设是**推（push）**到组件字段上，不是每帧读取。注意缺键回退用的是表内硬编码值而**不是 CDO 默认**（例如 `BrushSize` 会变 0 而不是 0.1）。`UseRenderTargetAsInput` 开启时跳过密度纹理的 scale/offset 写入。

组件覆盖优先于预设：`OverwritePresetDensityInput` / `OverwritePresetVelocityInput`。

**运行时切换**：`LoadPresetAsset` 立即改写组件字段，但**不重建** RT/MID；要让新值真正进材质，需再调 `InitializeSimulation()`（`ResetSimulation` 只清缓冲，不够）。

### 预设与性能参数的边界（重要）

原版 `NinjaPreset` 结构体共 **35 个字段** = 33 个数值 + `EraserMode` + `MetaData` —— 与本地 `UFluidNinjaPresetAsset` 完全一致。本地 `Presets/` 主目录 **338 组 `DT_*` + 338 个 `DA_*`**；项目共转换出 344 个 DA，差额来自 `Tutorial/Misc`、`UseCases/016_Caustics` 等分散目录（与 [预设 DA 文档](FluidNinjaDataAssets.md) 的口径可以对齐）。

关键设计：**预设只管"效果长什么样"，不管性能**。分辨率、迭代次数、精度、LOD、降采样都**不在预设表里**，由组件 / 内存池 / Actor 侧控制。调性能不要去翻预设。

### 最影响观感与性能的旋钮

- 分辨率 `ResolutionX/Y`（默认 256×256）、`SimPrecision`（16/32 bit）
- 压力求解：`UsePressureSolver1__DefaultIs2_`、`PressureSolver1_MaxIterations`(5)、`PressureSolver2_MaxIterations`(1)、`PressureSolver2_KernelReduction`(1.0)、`HalfResPressureAndDivergenceBuffers`
- 采样率：`MaxSamplingFPS`(60)、`MinSamplingFPS`(30)、`SamplingFPS`
- 世界/局部空间：`TraceMeshMovingInWorldSpace`（量化器模式）、`SimAreaClamp`(true)、`EnablePainterDoubleBuffering`、`BrushNoiseInWorldSpace`
- 笔刷缩放链：`BrushScaledInverselyByTraceMeshSize`(true)、`GlobalBrushScale`、`UserInputBrushScale`、`PrimitiveObjBrushScale`、`SkeletalMeshBrushScale`
- 输出：`OutputMaterialSelected`（默认 1 = `MI_DensityBuffer_Translucent`）、`TraceMeshInvisible`
- 输入：`UsePAINTER_V2_ToTrackObjects`、`PV2_*`、`UseInputMaterials`、`CollisionMask`(默认 `T_maskframe_256`)

---

## 9. LOD、激活与内存

- **Tick 方式**：`TickGroup = TG_DuringPhysics`，`TickInterval = 0.0083`。默认 `UseUnrealNativeEventTick = false`，实际频率由 `Delay` 自驱动链决定（初值 `1/MaxSamplingFPS`）。`TickComponent` 里手动调 `ProcessLatentActions` 是这条链的命脉——删掉它模拟会静默停止。
- **LOD**：按 Owner 到相机距离在 `LOD_NearBound`(2000) / `LOD_FarBound`(5000) 间分 `LOD_Steps`(5) 档。`LOD1_ReduceSimQuality` 降压力迭代；`LOD2_ReduceSamplingFPS` 降采样率并同步调整 `TickRateCustom`。`TexelSizeMult = Speed × max((MaxSamplingFPS/SamplingFPS)×0.5, 1)` 补偿降频，使流体视觉速度不随采样率变化。
- **激活**：`SimActivatedByPawnProximity` + `ActivationVolumeSize` + `Activator`/`ActivatorType`。离开范围时按 `TraceMeshInactiveBehaviour` 处理（保持末帧 / 变灰 / 隐藏）；保持末帧的做法是新建 64×64 预览 RT 冻结画面。
- **内存池**：原版由 `NinjaLive_MemoryPoolManager` 统一管理容器容量（`AutoConnectToMemoryPool_IF_Found`、`SelfService_IF_PoolEmpty`、`MemConsumption`）。**C++ 侧这些字段目前没有运行时消费点**，池化行为未移植。
- **可见性暂停**：`PauseSimWhenNotVisible` **CDO 默认为 true**，配合 `WaitBeforePause` 使用。

---

## 10. 水体 2D 分支（实验版）

`SimulationMode = SideViewWater` 时完全绕开 GPU 烟/火链：不建任何 FluidNinja RT、不建 CoreSim MID、不跑 `CoreFluidsimOPs`、不跑 LOD、不建 Painter v2。

- 网格：默认 96×96（Clamp 16–256），`DomainWidthMeters`=2，**`Mass` 是体积分数不是高度场**，UV 的 y 向下增长。
- 求解顺序：U 面半拉格朗日回溯 + 阻尼 + CFL 钳制 → V 面同上并加重力 → 压力 Jacobi 迭代（默认 40，空气零压、固体 Neumann）→ 速度修正 → **有界守恒输运**（先限供体、再限受体，而不是事后裁剪超量）。
- 固定步长：`FixedTimeStep`=1/120，`MaxSubsteps`=8，超时丢弃积压。
- 输出：单张 `RTF_RGBA32f`，通道 `R=水量占比, G=格心 U, B=格心 V, A=固体`；每帧用 `ENQUEUE_RENDER_COMMAND` + `UpdateTexture2D` 同步上传（96×96 约 147 KB/帧）。
- API：`InjectWaterUV(UV, RadiusUV, FillDelta, VelocityMetersPerSecond)`、`GetWaterVolume()`。
- `WaterInteractionAddsLiquid` 默认 **false**：角色移动只施加速度冲量，不会凭空加水。

细节与已知边界见 [水体 2D 文档](FluidNinjaWater2D.md)。

---

## 11. 编辑器预览

不 Play 即可在原组件上跑模拟，开关在 **组件** 上（`bEnableEditorPreview` / `EditorPreviewFPS` 默认 30 / `bEditorPreviewBrush`）。
设计要点：**不创建替身 Actor**，直接在作者组件上运行，靠 `GetTransientPackage()` 里的备份对象在保存、进 PIE、切图、删除时还原参数与 TraceMesh 状态。预览期间组件自身不 Tick，由 `FTickableEditorObject` 按 `EditorPreviewFPS` 步进。
刻意不做：标签外部输出、MPC、LOD 分档、邻近激活。

---

## 12. 在本项目的现状

### 已完成的迁移（2026-09-15，见 [集成记录](FluidNinjaIntegration.md)）

- 插件 `Plugins/FluidNinjaCpp`（Runtime 模块名保留，兼容 `/Script/FluidNinjaCpp` 引用）。
- 完整 `Content/FluidNinjaLive`（2,001 文件 / 约 553 MB）原路径保留；11 个 `BP_Level01_*_Cpp` 示例 + 对照地图。
- 344 个预设 DT 转为 `DA_`（[预设 DA 文档](FluidNinjaDataAssets.md)）。
- 配置：`DefaultEngine.ini` 新增 `FluidTrace` 追踪通道，启用 `bSupportUVFromHitResults`。

### 角色接入（**尚未写入任何文档**）

本次只读依赖扫描发现，流体系统**已经挂到角色上**，与集成记录里"本次不向 DevelopmentMap 添加 Actor、不改战斗/角色和 GameMode"的当日范围描述已不相同：

| 资产 | 内容 |
|---|---|
| `/Game/Blueprints/BP_AscendPlayerCharacter` | 含 `FluidNinjaCppComponent`（组件名 `FluidNinjaCpp`，共 14 个子对象） |
| `/Game/Blueprints/BP_AscendFighter` | 同样含 `FluidNinjaCppComponent` |
| `/Game/__ExternalActors__/Maps/DevelopmentMap/...` | **不是**独立流体 Actor，而是放置的 `BP_AscendPlayerCharacter` 实例，绑定 `DA_Fluid_Character_Fire`，实例上还序列化了运行时字段（`TraceMeshPos`、`TraceMeshSizeCoeff` 等） |
| `/Game/ArtAsset/VFX/Fluids/Character/` | 项目自制 4 个资产：`DA_Fluid_Character_Fire`、`DA_Fluid_Character_Water`（均为 `FluidNinjaPresetAsset`）、`MI_Fluid_Fire_001/002`（基于 `M_NinjaOutput_Basic`） |

两个角色蓝图引用的流体依赖一致：`NinjaLiveTraceMesh`、`DA_NinjaLive_Flamo3`（预设）、`MI_DensityBuffer_Red`（输出）、`T_TurbulenceRound_velocity`（速度噪声）、`T_maskframe_256`（碰撞遮罩）、`RT_FluidTemp1~4_clamped`、`MI_Orb_ColorPaintBuffer_Blue`，以及整套 `MI_Float` 求解材质。

> 这一节是**只读依赖扫描的结论**，未进 PIE 观察角色身上的流体表现，也未核对参数是否按角色尺寸调好。是否需要补一份角色接入文档、以及 `DA_Fluid_Character_Water` 目前是否被任何关卡使用，都待确认。

### 未接入

`/Game/Maps/DevelopmentMap` 之外的正式关卡、其它敌人、GameMode 均无流体引用。

---

## 13. 关键坑

1. **组件挂角色时"没反应"的头号原因**：普通 Actor 走 `GatherOwnerInputs`，只追踪 `ContinuousInteractionBoneNamesExact` 里**明确列出**的骨骼；空列表不会自动采集整副骨架（与 Actor 版重叠采集的语义相反）。
2. **`UsePAINTER_V2_ToTrackObjects` 会强制打开 `EnablePainterDoubleBuffering`**；而 `SingleTargetMode_LEGACY` 会强制关闭 Painter v2。两个开关互相影响。
3. **`UE5EAFLAG` 名不副实**：实际语义是"启用基于速度的笔刷衰减"，与 UE5 EA 无关。
4. **大量遗留字段只是参数契约**：`DrawInternalRenderTargetToExternal`/`InternalRenderTargetsToExport`/`ExternalRenderTargets`、`SelfService_IF_PoolEmpty`、`MemConsumption`、`SingleTargetMode*_LEGACY` 等在 C++ 侧**无消费点**，改了不生效。（依据：调用链与全量检索；源码无 TODO 标注）
5. **`TraceMeshDeltaPos` 是累计 UV 偏移**，不是位置增量（源码注释已标明）。
6. **MID 索引是硬编码魔数**（`2+Flip`、`8+Solver+Flip*2`、`12+Solver+Flip*2`、`16+Flip`）。`CoreSimMaterials` 数组顺序或长度一变就会拿到 nullptr，而 `InitDone` 要求 5 个求解 MID 全非空——否则整套模拟不启动，只留一行 Error 日志。
7. **模拟频率与帧率解耦**：暂停、时间膨胀、低帧率都会改变推进方式；`ApplyDelayedSimulationSpeed` 读取的是 Delay **完成时**的 LOD/Speed。
8. **WorldOffset 的负值量化语义**：`QuantizerStepSize` 由枚举映射到 `{-3,-2,-1,0,1,...}`，负值分别是"偏移恒零 / 乘系数 / 带补偿 / 直接用世界 Delta"，不是简单的步长。

---

## 14. 未移植 / 未实现

- 内存池管理器（`NinjaLive_MemoryPoolManager`）的池化分配与回收。
- RT 导出到外部 uasset（`DrawInternalRenderTargetToExternal` 系列）。
- `FluidNinjaPerformance.cpp`、`FluidNinjaCppRuntimeSmoke.cpp` 自动采集/测试入口（迁移时按计划排除）。
- 不是 Shipping/cook 验证，也不是全预设、全材质链的视觉等价验收。

---

## 15. 若要继续深入，建议的下一步

1. **进 PIE 实机确认角色身上的流体**：快速连按、闪避、受击、死亡时流体组件是否随 Tick/LOD 正常推进（按项目约定，手感与表现必须实机确认）。
2. 用编辑器预览核对 `DA_Fluid_Character_Fire` / `DA_Fluid_Character_Water` 的参数是否与角色尺寸、相机距离匹配（`TraceMeshSize` 直接影响笔刷半径换算）。
3. 补一份角色接入文档，修正集成记录里已过期的范围描述。
4. 性能：按 [优化待办](FluidNinjaOptimizationBacklog.md) 先补 trace scope 与同相位采样，再谈削减 pass。

---

## 16. 官方限制、生态与待核实项

### 官方限制（影响接入决策，务必先看）

- **不支持多人游戏 / 不复制（not replicated）** —— 多来源一致。本项目是单机 ACT，无影响，但不要把它放进需要网络同步的表现层。
- 官方自述定位：**"不是一个稳健的'整个世界'系统，而是为大量分散的局部交互设计的"**。这与本项目"角色身上挂组件"的用法一致；不要指望用它做整片海洋或全球体。
- 作者原话：**学习曲线约一周，不是拖放即用**。本项目的角色接入因此值得单独立文档。
- **未找到官方给出的"同时运行 N 个模拟"的具体数字** —— 标记为未能证实，不要引用任何具体数字。定性的性能参数见 [优化待办](FluidNinjaOptimizationBacklog.md)。

### 生态已换代

`FluidNinja LIVE-2` 已于 **2026 年 9 月**发布，官方定位为**全新软件而非 LIVE-1 的修改版**：把 Blueprint 函数从 CPU 搬到 GPU、模拟改到 **Niagara Simulation Stages**，要求 **UE 5.6+**，目前**仅 Windows**。
本项目在 **UE 5.5 + LIVE-1（1.9.54.x）**，**不能直接升级**；LIVE-2 的定价与授权升级关系属外部信息，未在本项目核实。

### ⚠️ 查资料时的头号陷阱：LIVE-2 的参数名不能套到本地

目前**网上能查到的官方文档与参数参考页基本都是 LIVE-2 的**（`majorsmash.github.io/fnl-docs-v2`），而 LIVE-2 重构了参数体系。已核实：下面这些 LIVE-2 参数在本地 LIVE19 的参数契约里**一个都不存在**：

```
ExtentsXYZ   NeighborCellNumberXY   MaxInteractionsPerSimArea
DataChannelThroughput   PaintBufferDownScaleFactor
FieldBufferDownScaleFactor   EnableCrudePressureSolver   SimQuality
```

LIVE-1 的对应物是另一套名字：降采样用 Actor 上的 `DownscaleCollisionPainterResolution` / `DownscalePressureResolution`，强度用组件上的 `ResolutionX/Y`、`PressureSolver1_MaxIterations` / `PressureSolver2_MaxIterations`、`SimPrecision`、`HalfResPressureAndDivergenceBuffers`。
同理，LIVE-2 的 "Live Core Niagara System ← Live Component ← Live Actor" 三层架构是 **LIVE-2 的**；LIVE-1 是 `NinjaLiveComponent` + 8 张 RT 的蓝图体系。**照搬 LIVE-2 文档调参 = 白忙**。

### 两条可直接采纳的官方建议

- **TAA 权重设为 0.25**（UE 默认 0.04）。作者的理由是避免高频纹理空间变化（瀑布表面之类）产生拖影 —— 这是 LIVE-1 时代就被沿用为效果关键项的设置，本项目若发现流体表面"糊/拖尾"，先查这里。
- **`NinjaLive_Utilities` 不要留在宿主工程里**。官方明说它只是演示辅助（自动 possess 最近的 Pawn、显示鼠标、调 AA/景深/运动模糊质量、解除编辑器 120 FPS 上限），*"Functionally, it does not contribute to ninja setups - and should not be used in the host project, once ninja is merged."* 本项目迁移时未复制它，符合官方建议。

### 能力上限：官方口径 vs 本地事实

- **跟踪能力**：官方称可跟踪"数百个物体和骨骼"（含 MetaHuman 骨骼），但**没有给出具体数字**。本地可核实的事实是：骨骼名过滤器留空会追踪**全部**骨骼而严重掉性能 —— 别拿"官方说能跟踪数百根"当成可以随便留空的理由。
- **内存池为什么存在**：每个模拟实例默认独占 8 张 16-bit RT，多实例会迅速吃满 VRAM —— 这正是原版 `NinjaLive_MemoryPoolManager` + `SimContainerCapacity` 要解决的问题。本地 C++ **未移植**该池化（见 §14），所以多放几个流体实例时要自己盯着显存。

### 待核实项（不要当已验证结论）

1. **C++ 移植版的来源**：官方 LIVE-1 描述称"不含 C++ 代码、预编译元素或第三方内容"，但内容包里确实存在 `Cpp/` 目录与 BP-vs-C++ 对照地图（`NinjaLive_BP_vs_CPP_AllCases`、`Perf_NinjaLive*_Native` vs `_Reference`）。
   证据**倾向自研移植**：`NinjaOriginalName` 元数据、"Order follows CoreFluidsimOPs in the reference graph"、"Despite its name the Blueprint's TraceMeshDeltaPos is..." 一类对照注释，以及 `FluidNinjaPresetAsset`、水体 2D、编辑器预览都是本项目迁移期新增的形态。但**未能最终证实**，建议向当事人确认。
2. **角色接入未实机验证**（见 §12）：只做了只读依赖扫描，没有进 PIE 观察表现。
3. `DA_Fluid_Character_Water` 目前是否被任何关卡使用，未确认。

---

## 17. 官方教学顺序（要深入时的阅读路径）

内容包自带教程关卡，按文件名即可还原作者的推荐顺序（`Content/FluidNinjaLive/Tutorial/Levels`）：

1. `Level00_LIVE19` → `Level01_NewIntro_LIVE18`：总览
2. `Level02A_KeySettings_LIVE19` / `Level02B_CriticalSettings` / `Level02C_LineTracingSource`：**关键设置与射线上游**
3. `Level03_SimulationInputs_LIVE17`、`Level04_WorldSpace_LIVE17`、`Level32_WorldSpace_SimplePainter_Quantizer`：输入与**世界空间/量化器**
4. `Level05_InterfaceAndSequencerControl`：接口控制与 Sequencer
5. `Level07_SimplePainter`、`Level33_Tagging_LIVE19`：SimplePainter 与**标签驱动输出**
6. `Level34A_Painter_v2_Primitives_LIVE19` / `Level34B_Painter_v2_Bones_LIVE19`：**Painter v2**（图元 / 骨骼两条路径）
7. `Level20A/20B_Niagara_LIVE17`、`Level23_VolumeFog_LIVE18`、`Level24*_VolumeClouds`、`Level30A_VolumeSmoke_LIVE19`、`Level31*_Mistvalley`：Niagara 与体积链
8. `UseCases/` 下一个 UseCase 一张地图（`001` 世界空间水 → `018` 雪/沙），按需查阅

对本项目最相关的三张：`Level02A/02B`（关键设置）、`Level32`（世界空间+量化器）、`Level34A/34B`（Painter v2 —— 角色骨骼交互正走这条路径）。
