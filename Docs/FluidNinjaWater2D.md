# 侧视二维水体（实验版）

## 使用

- 组件 `Simulation Mode = Side View Water`，指定 `Water Preset`；原有 `Default Preset (Data Asset)` 仅供烟火模式使用。
- 可复用普通 Actor/角色上的 `Trace Mesh Reference`，也可放置 `/Game/FluidNinjaLive/Cpp/Water2D/BP_Water2D`。
- 演示地图：`/Game/FluidNinjaLive/Cpp/Water2D/NinjaLive_Water2D_Demo`，含水柱释放、水团下落、两块挡板三个独立例子。编辑器预览和 PIE 都使用同一水体内核。
- 挂载位置、旋转、显示大小仍由 TraceMesh 决定。物理网格宽度由 DA 的 `DomainWidthMeters` 决定，不自动随渲染网格缩放。

## DA 参数

- `GridWidth / GridHeight`：16–256；默认 96×96。每格为正方形，物理高度等于宽度乘网格高宽比。
- `Gravity`：沿 UV 的 +V 方向（向下），单位 m/s²；不是跟随世界重力方向。
- `PressureIterations`：自由液面压力 Jacobi 迭代，默认 40。
- `VelocityDamping`：速度阻尼。
- `FixedTimeStep / MaxSubsteps`：固定步长及单帧上限。超时丢弃积压，防止低帧率无限补帧；严重卡顿会导致模拟慢于真实时间。
- `InitialWaterRect`：初始填水矩形，四个值为 MinU、MinV、MaxU、MaxV；重置时重新播种。
- `SolidRects`：静态障碍矩形。改动后需重新初始化或重置；外边界四面均封闭。
- `WaterColor / Opacity`：水体颜色与透明度。

## 交互

`InjectWaterUV(UV, RadiusUV, FillDelta, VelocityMetersPerSecond)`：显式注水/排水/速度扰动；FillDelta 为每次调用的格子填充量变化，不是每秒流量。连续水龙头请传入 `流量系数 × DeltaSeconds`；负值排水，0 只扰动。

已有骨骼/笔刷输入可作为水体扰动。`WaterInteractionAddsLiquid` 默认 false，避免角色移动凭空加水；开启后才按原 BrushStrength 加水。旧笔刷的速度转换属于视觉交互尺度，不是严格物理力标定。

`ResetSimulation` 恢复初始填水；`InitializeSimulation` 重建分辨率及资源。结构参数不在 PIE 中自动重建；Gravity、阻尼、压力迭代、颜色等读取当前 DA 值。

## 内核与边界

本版是 **CPU 原生 C++ 数值原型 + GPU 材质展示**，不是已有烟火材质换个蓝色，也不是 GPU 计算解算器。计算运行在游戏线程，不适用于同时放置大量高分辨率水槽。

- 二维交错网格速度，半拉格朗日速度输运，重力及阻尼。
- 水格压力迭代，空气零压力，障碍零法向流速。
- 有界保守水量转移：每条面通量等量从来源扣除、加入目标，限制来源可用水量与目标容量；不在最后裁剪超量来伪装守恒。
- 固定步长、速度限制；以稳定、小规模实验为优先。
- 这不是几何 PLIC/高阶 VOF。接收格容量限制会增加数值阻尼，满格内部输运较保守，边缘会扩散；不宣称精确不可压缩或高保真飞溅。
- 暂无 Marching Squares 网格、表面张力、液滴粒子、动态刚体障碍、旋转容器重力或双向刚体耦合。
- 输出纹理为 R=水量占比、G/B=格心速度 m/s、A=固体标记，不兼容烟火的通道打包；使用专用 `M_Water2D`。
- `GetWaterVolume` 返回二维水面积（m²，可理解为单位厚度下的体积数值），用于检查无源水量变化，不是三维网格体积。

## 资产生成与验证

`Scripts/SetupFluidNinjaWater2D.py` 只创建缺失的新水体资产，不覆盖现有资产；修改过材质或 DA 后重跑不会重置用户设置。

数值测试：`FluidNinja.Water2D.ConservationAndGravity`、`FluidNinja.Water2D.ObstaclesAndInjection`。编译/数值通过不等于材质和编辑器生命周期通过；实测结果另行记录。

### 2026-09-16 实测

- ProjectAscendEditor Win64 Development 编译成功，见 `Saved/Water2DTests/Build.log`。
- 两项数值测试通过：下落、封闭边界守恒、完整固体挡墙、显式注水/排水及纯速度扰动。40×40 水团运行 360 步：水量 160.00000000 → 159.99998033，重心 V 从 8.5 → 37.3469。
- 交互编辑器测试通过：三种预设均有非零、有效 GPU 纹理；90 个预览 Tick 后水量保持在 0.02% 误差阈值内、水团重心下降；Tick 不弄脏地图；关闭预览释放 RT；保存/PIE 暂停及退出恢复成功。
- GPU 回读测试结果：`Saved/Water2DTests/runtime.json`；数值测试结果：`Saved/Water2DTests/index.json`。
- 初次回读测试漏读最后一行/列，导致表观水量下降；已按引擎实际读回范围修正脚本并完整重跑通过，不通过修改容差掩盖。
- 显示检查使用 `Scripts/CaptureFluidNinjaWater2D.py`，截图 `Saved/Water2DTests/Water2D_Demo.png`。演示相机已按 +V 向下摆正。后台限速仅在测试/截图期间临时关闭，结束后恢复。
- 未完成 Shipping/cook、跨平台、大规模性能以及液体高保真验收。
