# 场景燃烧与烟尘

环境效果由 `UAscendEnvironmentSubsystem` 管理。每个活动分块使用独立的 `AAscendSceneFluidActor`，拥有自己的 Ninja、输入 RenderTarget、模拟缓冲和输出 MID。管理器不查找角色 Ninja，不写角色输入 RT，也不随角色元素切换修改预设。火焰和烟尘分开分配画布。默认最多 6 个画布，按镜头距离选择，停止输入后保留 3 秒尾烟再销毁。

场景发射器使用 `M_SceneFluidSource` 将笔刷叠加到画布自己持有的 RGBA16f 输入 RT：RG 是有符号速度，B 是密度。每个输入点复用独立 MID，避免延迟渲染时多笔刷参数互相覆盖。Ninja 通过现有 SignedVelocityRenderTargetInput 管线消费并清空该 RT；不启用 Niagara 碰撞采集，也不依赖玩家画布的采集系统。

`DensityTxtScale=0` 是源纹理的一比一映射（核心材质实际使用 `1 + 参数值`），不允许将其设为 1。画布不会使用“未被渲染就暂停”开关，避免初始透明输出导致发射永远无法开始；场景管理器负责距离和数量预算。

## 使用

- 配置资产：`/Game/Environment/DA_Environment`。火和烟各有独立的 DA、MI 副本，均位于同一目录。运行 `python Scripts/RunEditorPython.py Scripts/SetupEnvironmentCombustion.py` 可幂等安装；已有 DA 调参不会被覆盖。
- `Scene FX / Fire Canvas Height Offset` 控制火焰 Ninja 显示平面的额外高度，默认 100 cm。只抬高火焰显示网格，不移动燃料、草根粒子源或烟尘画布；固定 XY 输入映射不受 Z 偏移影响。
- PIE 自动注册 PainterlyGrass 包的 ISM/HISM 植被。其他实例组件可以添加 `AscendCombustible` 标签，但其材质需要遵循下述自定义数据契约。
- 火属性近战沿实际刀刃定向碰撞盒扫掠加热，水属性近战降温、增湿；不再使用刀身外接球加 60 cm。现有近战区域技能复用其伤害盒的位置、旋转和尺寸。普通远程投射物在发射时记录元素，在落点影响半径内的植被。没有碰撞的草不会阻挡投射物；击中地面后作用于附近草。其他专用技能、龙技能需显式调用 `ApplyElement` 或 `ApplyElementBoxSweep`，当前没有自动拦截所有技能特效。
- 蓝图获取 `AscendEnvironmentSubsystem`，调用 `ApplyElement(Position, Radius, Element, ExposureSeconds)`。仅已登记的燃料接受作用，不能在空地凭空种出可燃物。
- `ApplyElementBoxSweep(From, To, HalfExtent, Element, ExposureSeconds)` 接受世界空间盒尺寸和起止姿态（忽略 Transform 缩放）。静止区域技能传相同起止姿态；球形范围使用 `ApplyElement`。植被按根部到网格顶部的竖直段判定接触，横向不额外扩大范围。
- `Burn / Enable Fire Spread` 默认关闭，使燃烧停留在攻击命中的草上；开启后才按网格向邻草传热。
- 外部静态可燃物可配对调用 `RegisterFuelAt` / `UnregisterFuelAt`。同格注册计数；删除最后一个燃料所有者后停止燃烧，保留该位置历史炭化记录。当前接口是位置格登记，不是可移动刚体的燃料组件。
- 后续破碎事件调用 `EmitSceneEffect(BreakLocation, Dust, Radius, Density, Duration, Velocity)`；返回句柄 0 表示参数无效或超过预算。移动烟源用 `UpdateSceneEffect`，提前停止用 `StopSceneEffect`。源有有限生命周期，原物体销毁不会留下永久发射器。Dust 当前共用 Smoke 风格。

## 状态与性能

默认 100 cm 的三维稀疏格，固定 0.1 秒逻辑步进，每帧最多补 4 步。草实例独立记录受热、燃料消耗、湿度和冷却，避免同格未命中实例一起燃烧；网格保留手动燃料和可选蔓延状态。冷却后的炭化数据保留到世界结束。邻居热量统一延后写入，避免 TMap 顺序影响同一步内的蔓延。静态遮挡物阻挡格间传热。

玩法风采用 DA 的 `GameplayWind`，叠加已有风源的 CPU 形状和强度采样（加速度乘 0.2 秒的近似响应）；Blocker 最后处理。不回读 GPU 风体积。该近似不是完整流体速度求解。现有 AscendWind 注册表在专用服务器上不可用，因此服务器上的动态风接入仍需独立设计。

每个画布最多 32 个发射源，独立临时源默认最多 256 个。超过画布预算的区域保留燃烧逻辑。画布不迁移重用到另一个区域，避免残余烟火出现在新位置。输入只在 Ninja 实际执行模拟时提交，暂停期间不堆积笔刷。缺失效果资产时每 5 秒重试，不影响燃料状态。

## Niagara 粒子输入

燃烧区域 → `NS_SceneCombustionSource` 世界空间 CPU 粒子 → Export Particle Data 回调 → 场景独立输入 RT → Ninja。燃烧格不再直接向 RT 画圆。每个画布只有一个 Niagara 组件，发射器轮流访问实际草根，已生成粒子留在世界空间上升；粒子没有任何可见 Renderer，只提供位置、速度、半径；所有可见火/烟效果由场景 Ninja 的输出材质绘制。运行时也强制关闭 Niagara 渲染，防止替换源资产后意外显示粒子。火和烟的画布、粒子组件、回调目标、输入纹理均各自独立，不调用角色 Binder。

在 `DA_Environment` 的 Scene Particles 中调发射率、寿命、输入半径、密度及每画布粒子上限（硬上限 64）。发射率同时受寿命与容量约束。CPU 粒子通过回调传位置、速度、半径，无 GPU 读回；回调包含世界分区位置偏移。灭火后发射率归零，存活粒子完成寿命，之后沿用流体尾烟和画布回收。超过 0.15 秒未收到新粒子数据时清除旧输入，销毁时解除回调并立即停用粒子，避免永久残留的源。

`GetParticleInputCount` / `GetParticleInputPositions` 可在 PIE 查看实际导出结果。此版使用同一个粒子驱动资产分别驱动火和烟；可以修改这个 Niagara 资产的运动模块，但需保留 `User.Callback` 导出接口和现有 User 参数。

植被实例每 2 秒重新发现，检查组件生命周期及实例数量。写材质数据前验证实例位置，防止删实例造成索引交换后烧错草。重新登记按实例原位置恢复燃烧状态。组件增加自定义数据容量时保留原有槽位。

## 材质契约

`M_Painterly_FoliageWind` 使用 PerInstanceCustomData **6 = 炭化程度、7 = 燃烧亮边强度**。这些槽位由此系统独占，其他材质需主动适配；WPO、法线、透明遮罩保持原接线。版本 3 使用两层空间 Gradient/Perlin 噪声作为局部炭化遮罩，仅燃烧边界叠加橙黄色自发光。噪声使用排除 WPO 的世界位置，焦痕不随时间游走；亮边随时间轻微闪动，并随 7 号槽在灭火时熄灭。未燃烧部分保留原色和原有自发光，燃尽部分完全焦黑。材质实例 Combustion 分组可调 BurnNoiseScale、BurnEdgeWidth、BurnEdgeIntensity、BurnEdgeColor。不为每株草创建 Actor 或 MID。此版本保留烧焦植株几何，不删除实例。

火源取实际草根位置（抬高 18 cm、小范围输入），画布 XY 中心取分块中心，高度取该区首个火源高度。画布固定在世界 XY 平面，法线 +Z，不面向相机；输入直接使用粒子的世界 XY 位置、XY 速度，无视角投影。粒子的竖向运动仅影响模拟源数据，不单独绘制火苗。共享 Ninja 仍是二维模拟，画布不贴合起伏地形；粒子来自各自草根的实际高度。

安装前的母材质备份位于 `Backup/EnvironmentCombustion/M_Painterly_FoliageWind.uasset`。场景效果目录已加入 Always Cook。

## 验证与边界

- 2026-09-29 草材质版本 3：加入空间 Perlin/Gradient 遮罩与窄带橙黄亮边，未烧区域保留原色。PIE 截图复核局部亮边；水灭火后自定义槽 7 归零、槽 6 保留焦痕，粒子输入、切风隔离及画布回收检查通过。`SetupFoliageBurnMask.py` 重复运行不增加材质分支。截图 `BurningReverse.png` / `Charred.png` 分别记录燃烧与灭火状态。
- 2026-09-29 纠正显示职责：彻底移除源 Niagara 的 Renderer，并在运行时关闭其渲染；源不再绑定火苗材质或可见尺寸。所有可见效果由场景 Ninja 绘制，画布仍为固定 XY / +Z。编译及两项自动测试通过，其中明确检查 Renderer 数量为 0；PIE 确认无可见粒子时火/烟输入和流体密度仍有效。
- 2026-09-29 粒子版（下述可见 Sprite 方案已撤回）：画布固定 XY / +Z，取消透视投影路径；编译成功，两项 `Ascend.Environment` 自动测试通过。最终 PIE 实测火 / 烟各收到 37 / 9 个粒子，独立流体密度非零，镜头换向不改变画布法线，切风隔离、用水灭火及尾烟回收通过。两视角截图复核可见火苗粒子。资源生成器重复连接参数导致的编辑器断言已修复并重跑验证；粒子 Sprite 尺寸直接绑定 User.SpriteDimensions，避免初始化模块尺寸模式影响结果。
- 2026-09-29 位置与外观修正：编译成功，`Ascend.Environment` 三项测试通过（新增多视角投影、平行射线和相机背面检查）。PIE 火/烟密度、切风隔离、水灭火、源过期和画布回收通过；检查 `Burning.png` 与 `BurningReverse.png` 两方向截图。截图中的灰色烟团是测试额外注入的 Dust 源。草地去除整株红光，火舌仍使用现有 Ninja 预设，并非完整复刻参考游戏的美术效果。
- 2026-09-29：Development Editor 编译成功；`Ascend.Environment.Combustion` 与 `Ascend.Environment.SceneIsolation` 均通过。最终 PIE 检查确认两个独立场景预设、火/烟各自非零 GPU 密度、玩家切风不改场景预设、水灭火后保留炭化、临时源过期以及尾烟结束后画布数量归零。截图已检查，修复了输入 UV 重复平铺造成的空中重复火焰。
- C++ 自动化：`Ascend.Environment`，覆盖热阈值、灭火、湿度、复燃、燃尽、时间步、源预算、句柄失效、独立 Ninja 所有权及延迟生成时的画布尺度。
- `python Scripts/VerifyEnvironmentCombustionPIE.py`：在当前 DevelopmentMap 内启动临时 PIE，点燃草、切换玩家风属性、注入独立烟尘、检查 GPU 密度及实例炭化、用水灭火，结束 PIE 后恢复编辑器状态。报告位于 `Saved/EnvironmentCombustion`。
- 当前为单机环境交互基础版：未实现燃烧状态网络复制、跨游戏存档、角色持续灼伤、树木分段燃烧和 Chaos 破碎事件绑定。烟尘通用入口已可用，破碎本身不在本次实现内。
- 大面积火灾 GPU 性能及美术效果仍需正式场景压测与调参；数量上限不是实测性能承诺。

## 世界坐标燃烧遮罩（当前显示入口）

草材质从场景独立的 `BurnMask` RT 取燃烧状态，使用不含 WPO 的世界位置：`UV = (WorldXY - BurnWorldRect.xy) / BurnWorldRect.zw`。UV 越界显式返回零，纹理使用 Clamp，不随摄像机转动或复用草的 UV。共享材质不会共享某一株草的燃烧值。

RT 为 2048²、RGBA16f，每个逻辑步重建；范围覆盖当前登记的植被根部并留 100 cm 边距。每个燃烧/炭化根部写入半径 25 cm 的局部方形 footprint，R/G 为炭化/亮边累积值，B 为重叠权重；材质除以权重，避免密集草的重叠加速炭化。流式植被改变边界时从 CPU 状态重新投影，未命中的区域保持零。此版采用 XY 地表投影，多层重叠地表尚未做高度分层。

实例槽 6/7 保留用于诊断和状态验证，材质燃烧分支已改用世界 RT。Ninja 仍接收独立粒子源，不用这张遮罩当烟火模拟历史。`VerifyWorldBurnMaskPIE.py` 用 120 FPS 单帧的窄刀刃盒接触验证局部点燃、RT 远处为零、灭火和画布回收，并保存截图。

## 场景效果 BP 调参入口

草地火焰使用 `/Game/Environment/BP_SceneFire`，烟尘使用 `/Game/Environment/BP_SceneSmoke`。`DA_Environment` 的 `Fire Actor Class / Smoke Actor Class` 指定实例类；资源缺失时报告错误并重试，不回退到裸 C++ Actor。

在 BP 的继承组件 `SceneNinja` 中调整 `Default Preset Asset`、`Output Materials`、分辨率、Tick 和 Ninja 参数；在 `TraceMesh` 中调整显示尺寸和 Z 高度。两个 BP 默认关闭 `Use Profile Presentation Settings`，运行时不会用旧 DA 的材质、预设、分辨率、高度或尺寸覆盖 BP。输入 RT 为每实例独立创建，粒子回调、固定 XY 映射和 Niagara 不可见约束由基类接入。粒子数量、注入半径和燃烧玩法继续由环境 DA 控制。

`SetupSceneEffectBlueprints.py` 首次创建时从现有 DA 拷贝表现配置，之后只维护实例类绑定，保留设计师在 BP 中的调整。后续修改 `Fire Canvas Height Offset` 等旧表现字段不会影响这两个 BP；请在 BP 的 TraceMesh 中直接调高度。
