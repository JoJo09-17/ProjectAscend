# FluidNinja 第一轮查询优化与 Trace 报告

日期：2026-09-21。正式采集：14:11:35–14:23:22（UTC+8）。状态：本轮实现、编译、采集和分析完成；不代表优化待办全部完成。

## 结论

本轮消除了交互点之间重复的世界 Actor 遍历，没有改变解算器、材质、分辨率、采样率或提交帧次。**多点压力场景稳定释放约 1.3 ms 游戏线程预算，但没有带来稳定的整帧耗时改善。**普通单点样例没有稳定收益。

- 世界射线压力场景：GameThread 2.3025 → 0.9599 ms，三组成对降幅中位数 57.81%；世界点注入耗时 1.5350 → 0.1896 ms。
- 单网格射线压力场景：GameThread 2.2166 → 0.8645 ms，成对降幅中位数 61.12%；世界点注入耗时 1.4538 → 0.0962 ms。
- 世界遍历次数分别从每帧 33 → 2、33 → 1；真实射线次数和交互点数量没有减少。
- 18 组原生旧／新路径配对，末帧 `RT_Composite`、`RT_Painter` 均逐字节相同；位置、上一采样位置、速度、笔刷尺寸数组相同。
- 39 次正式运行全部完成；3 项 FluidNinja 自动化测试通过，其中查询生命周期测试带一个测试 World 缺少上下文的清理警告。
- 本轮无渲染管线编译失败，没有修改共享引擎、材质资产、DA 或战斗代码。

[交互对照图](C:/Users/asus/.cursor/projects/d-JoJoEngine/canvases/fluidninja-query-optimization.canvas.tsx) 可切换 CPU、GPU、帧耗时、注入耗时和遍历次数。其数据来自本报告的正式统计，不使用试采数据。

## 1. Git 备份与改动边界

开始优化前，已将当时工程快照提交并推送到 `origin/main`，并通过 `git ls-remote` 核对远程哈希：

- 仓库：[JoJo09-17/ProjectAscend](https://github.com/JoJo09-17/ProjectAscend)。未推送到 upstream。
- 提交：[f5920fcdf7cef4b8daad5fc5debb230281bfa5c5](https://github.com/JoJo09-17/ProjectAscend/commit/f5920fcdf7cef4b8daad5fc5debb230281bfa5c5)。
- 提交信息：`chore: snapshot ProjectAscend before fluid optimization`。
- 快照涉及 5220 个文件；新增资源未压缩合计约 2.54 GB。编译产物、缓存和本机密钥配置没有加入。
- 快照以后其他任务继续修改的战斗代码、角色资产和材质均保留，没有混入本轮优化。远程提交是优化前快照；本轮优化及报告目前保留在本地，未再次推送。

## 2. 实际实现

### 普通 TraceMesh 的直接检测

现有引擎 `UPrimitiveComponent::LineTraceComponent` 的直接组件检测不使用世界 Actor 忽略列表。对于确切的 `UStaticMeshComponent`，不再为这一检测遍历世界。

自定义 StaticMeshComponent 子类可能重写射线函数，因此保留完整忽略列表，不直接跳过。显式 `NinjaLIVETraceExclude` 仍在每次查询时提交。

### 世界射线：同步采样内缓存

`GatherSimulationInputs` 和 `GatherOwnerInputs` 使用 `FFluidNinjaTraceQueryScope`。同一组件、同一次同步输入收集中的第一个世界查询构建忽略列表，后续点复用；离开作用域立即失效。

本轮有意没有实现长期 World 注册表：每次采样重新发现组件，可以保留动态生成、未注册组件以及同帧不同采样之间的变化，不引入注册表漏登记风险。独立外部调用继续实时构建列表。嵌套调用恢复外层作用域，不在 World、PIE 或帧之间共享缓存。

这不是异步化：Actor、组件、碰撞和提交仍在游戏线程执行，没有新任务、等待任务或额外一帧延迟。

### 计时与回退

增加输入收集、世界遍历、射线、世界点注入、Painter 更新、世界偏移、核心解算提交、材质绘制提交和标量转发等 CPU trace scope，以及 CSV 时间／次数计数器。GPU 继续使用引擎已有的 GPU trace 和 RDG 计数，没有为了计时改写渲染路径。

- `FluidNinja.OptimizeTraceQueries 1`：默认优化路径。
- `FluidNinja.OptimizeTraceQueries 0`：逐点世界遍历旧路径，用于回退及 A/B。
- 采集代码仅在 Editor 构建中编译，只有命令行显式传入 `-NinjaPerf` 才启用；正常编辑器不会自动启动基准测试。

## 3. 方法、环境与适用范围

环境：Ryzen 7 9800X3D（8 核 16 线程）、RTX 5070、驱动 32.0.16.1088、Windows 11 10.0.22631、自定义 UE 5.7.4。采集为 ProjectAscendEditor Development、D3D12、1280×720、`-game -RenderOffscreen`，不是 Shipping。

采集 DLL SHA256：`c73ba69352ecd4fc214739909963eba085210c148dea4e5659c277b90f1cfcce`。脚本在每次运行前以及结束时核对该 DLL 未变。

使用 ProjectAscend 内迁移的 `Perf_NinjaLive2_Native`、`Perf_NinjaLive4_Native` 和 `Perf_NinjaLive2_Reference` 隔离地图。通过 URL 指定 GameModeBase，防止生成正式项目中另一个带流体组件的角色；没有修改地图资产。

矩阵：

- Example2、Example4：各自原配材质、Solver2、单个实际模拟实例和原有交互点。
- World32：Example2 增加 32 个确定性世界点输入，加原有 1 点，共 33 点／帧；增加 1000 个 Actor，其中 16 个仅挂未注册且禁用的流体组件，用于构造真实忽略列表，不进行额外解算。
- Surface32：同上，但额外 32 点直接检测指定 TraceMesh，原有 1 点仍使用世界射线。
- World32Control、Surface32Control：相同压力场景，关闭 CPU/GPU trace，保留 CSV，检查 trace 开销是否制造假收益。
- 每条件 Mode 0／1 各 3 次，共 36 次；另加 BP2 诊断 3 次，总计 39 次。第二轮反转条件及旧／新顺序。

每次固定模拟步长 1/60 秒，预热 300 帧，记录 900 帧。关闭 VSync、帧率上限、平滑帧率和动态分辨率。`FrameTime` 是墙钟时间，不是固定的 16.67 ms。每份 CSV 剔除首尾各 5 帧：35,100 个原始测量帧，34,710 个分析帧。

表述约定：耗时是三次运行均值的中位数；p95/p99 是三次运行各自分位数的中位数；百分比是三组成对降幅的中位数，因此不一定等于显示的两项中位数直接相除。没有把相邻数千帧当成数千次独立重复，也未宣称统计显著性。

**这不是实际多角色骨骼性能测试，也不是完整战斗关卡测试。**没有覆盖所有 DA、Solver1、水体性能、Shipping、异步任务收益或真实鼠标输入延迟。

## 4. 结果

### Example2：单点负对照

- GameThread：0.7872 → 0.7895 ms；Frame：3.5934 → 3.5582 ms；GPU：2.0636 → 2.0930 ms。
- 世界遍历：1 → 1 次／帧。本来只有一个世界查询，本轮没有可合并的重复工作。
- 三次方向不一致，不能宣布稳定收益或稳定回退。

### Example4：较重原配效果负对照

- GameThread：0.8240 → 0.8235 ms；Frame：5.9496 → 5.9447 ms；GPU：5.2754 → 5.2724 ms。
- 世界遍历：1 → 1 次／帧。变化很小，本轮 CPU 查询改动没有解决该效果的主要帧成本。

### World32：世界射线压力

- GameThread：2.3025 → 0.9599 ms；成对降幅中位数 57.81%，三次均下降。
- 注入区间：1.5350 → 0.1896 ms；成对降幅中位数 87.53%。
- 遍历：33 → 2 次／帧；访问 Actor 总次数：33,759 → 2,046 次／帧。剩余两次分别来自额外测试点批次和原有交互批次。
- GameThread p95：2.7574 → 1.1061 ms；p99：2.9652 → 1.3175 ms。
- Frame：3.5528 → 3.5844 ms；p95：4.3170 → 4.4268 ms；p99：4.9165 → 4.9788 ms。
- GPU：2.1363 → 2.1239 ms。帧耗时变化方向不稳定，不能将 CPU 节省解释为整体 FPS 提升。

### Surface32：单 TraceMesh 压力

- GameThread：2.2166 → 0.8645 ms；成对降幅中位数 61.12%，三次均下降。
- 注入区间：1.4538 → 0.0962 ms；成对降幅中位数 93.39%。
- 遍历：33 → 1 次／帧；访问 Actor 总次数：33,759 → 1,023 次／帧。32 个直接组件检测不再扫描世界，仅保留原有世界交互点的扫描。
- GameThread p95：2.6721 → 0.9957 ms；p99：2.8235 → 1.1542 ms。
- Frame：3.5537 → 3.5814 ms；p95：4.3626 → 4.3814 ms；p99：4.9558 → 4.9798 ms。
- GPU：2.1373 → 2.1390 ms。整帧没有稳定改善。

### 关闭 CPU/GPU trace 的对照

- World32Control：GameThread 2.2396 → 0.9247 ms，成对降幅 59.11%；Frame 3.4871 → 3.4828 ms。
- Surface32Control：GameThread 2.1869 → 0.8363 ms，成对降幅 61.74%；Frame 3.4678 → 3.4673 ms。
- 两组 CPU 降幅均三次同向，说明收益不依赖 CPU/GPU trace 开启。CSV 和项目计数器仍存在，不能称为完全无测量开销。

## 5. Trace 证据与 GPU 判断

录制 27 份含 CPU/GPU 的 `.utrace`，合计 1,359,032,739 字节（约 1.36 GB）；另有 12 份关闭 CPU/GPU trace 的 CSV 对照。导出首轮 9 份 trace 的 GameThread、RenderThread、RHIThread、GPU，共 36 份计时 CSV，全部匹配到 `NinjaPerf.Steady` 区域。

该区域覆盖 902 帧，和最终 CSV 去边界后的 890 帧不是同一个窗口，不能混用分母：

- World32：`FluidNinja_WorldActorScan` 29,766 → 1,804 次；累计 CPU 时间 1.240685 → 0.089576 秒。
- Surface32：扫描 29,766 → 902 次。
- 两类场景旧／新 `FluidNinja_CollisionQuery` 都是 29,766 次：没有靠减少真正射线或丢掉输入获得收益。
- 所有 Native A/B 对的 RDG Pass 均值一致。Example2 与两种压力场景约 368.018 次／帧，Example4 约 401.018 次／帧；周期性附加工作使均值不是整数。绘制请求均维持原有 7 次／帧。

当前 BP2 诊断：GameThread BP 0.9062、C++ 0.7895 ms；GPU BP 2.0679、C++ 2.0930 ms；Frame BP 3.5532、C++ 3.5582 ms。两者 RDG Pass 均值均为 368.018，没有复现旧报告中固定多 1 个 Pass 的现象。这只说明当前一个配置的结果，不能宣布旧报告所有 GPU 回退已解决。

Example2 优化后的 RenderThread CSV 约 3.5525 ms，RHIThread 约 2.3425 ms，包含等待，不能与 CPU/GPU 耗时相加。对应 trace 的渲染线程主要 exclusive 事件包括 `WaitForTasks`、`CanvasDrawTiles`、`FRDGBuilder::AllocateTransientResources`、任务等待和 `DrawTileMesh`。它们提示下一步调查逐次材质绘制的 Canvas/RDG 提交与同步关系，但单靠这些 inclusive/exclusive 列还不能确认整帧关键路径根因。

GPU trace 导出有事件乱序／负持续时间警告，内存分析器还有 TagTracker 警告。因此 GPU 总量使用 CSV 交叉验证，不将 GPU 子事件简单求和；本轮不对内存分配改善作结论。UE 5.7 的计时导出在筛选 CPU 线程时仍混入 GPU 队列，分析脚本已减去 GPU-only 汇总，避免把 GPU 时间误报成 CPU 时间。

## 6. 等价与回归验证

- 18 组 Native 配对，在同一第 1202 个 World Tick 结束检查，`RT_Composite`、`RT_Painter` SHA256 完全相同。
- `PositionArray`、`LastPositionArray`、`VelocityArray`、`BrushSizeArray` 的末帧序列一致；两类压力场景确有 33 个输入点，并非空跑。
- 这是代表性场景的末帧缓冲和输入历史验证，不等于证明每个中间帧、每个预设、所有公开功能均等价。
- `FluidNinja.Optimization.TraceQueryLifetime` 通过：旧／新忽略集合、未注册组件、嵌套 World、外部调用、同帧下一采样增删组件以及生成／销毁 Actor。
- 两项 `FluidNinja.Water2D` 数值回归通过：守恒／重力，障碍／注水／排水；没有宣称水体性能得到优化。
- 自动化报告 0 失败、3 成功（其中 1 项有警告）：查询测试销毁临时 Actor 时提示测试 World 没有上下文。警告保留在原始报告，不是生产关卡错误或渲染编译失败。

排除的试采：初始试采受默认 GameMode 额外角色、预热相位差影响；随后一轮第 7 次被另一任务的保存／关闭脚本中断。上述数据均不在正式统计内，原始文件保留。最终重跑使用固定相位、关闭远程 Python 接口，并在每次启动前检查编辑器／分析／编译进程，另与战斗任务协调了独占采集窗口。

## 7. 下一步建议

1. **优先调查渲染提交与同步。**分离 Canvas 绘制、RDG 资源分配、RHI 提交与等待，确认关键路径后再考虑专用渲染／RDG 路径。不得直接删除 Pass 或改写上一轮缓冲依赖。
2. 在真实角色与多骨骼场景追加 CPU 采样。若仍受输入构建限制，再做骨骼筛选缓存、结构化轨迹键和临时数组复用；本轮的 58%–61% 不能直接推广到整个正式关卡。
3. 暂不把整个 Tick 放入异步线程。纯数据快照任务、批量任务阈值和同采样提交需另立测量；当前结果不支持为少量单点输入增加任务调度。
4. 长期 World 注册表、材质参数脏标记、水体 CPU/GPU 解算优化、Shipping 和全预设矩阵继续保留在待办中。

## 8. 文件与复现

- [统计与全部分位数](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921-Isolated/summary.json)
- [Trace 分线程摘要](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921-Isolated/trace-summary.json)
- [自动化结果](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921-Isolated/Automation/index.json)
- [世界射线旧路径 trace](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921-Isolated/World32-M0-R1/capture.utrace)
- [世界射线优化 trace](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921-Isolated/World32-M1-R1/capture.utrace)
- [单网格优化截图](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921-Isolated/Surface32-M1-R1/end.png)
- [完整构建日志](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921/Build.log)，[最终增量构建](D:/JoJoEngine/ProjectAscend/Saved/Performance/QueryOptimization-20260921/Build-final.log)

在 ProjectAscend 根目录、编辑器与编译均结束后运行。新采集请使用不同 `--run` 名称，脚本拒绝覆盖不完整目录。

```powershell
python Scripts/MeasureFluidNinjaQueryOptimization.py --run QueryOptimization-NewRun --repeats 3 --warmup 300 --samples 900
python Scripts/AnalyzeFluidNinjaQueryOptimization.py Saved/Performance/QueryOptimization-NewRun
python Scripts/ExportFluidNinjaQueryTraces.py Saved/Performance/QueryOptimization-NewRun
python Scripts/SummarizeFluidNinjaQueryTraces.py Saved/Performance/QueryOptimization-NewRun
```

大体积 trace、CSV、截图位于忽略的 `Saved` 目录，没有推送到 Git；报告、查询实现和复现脚本位于工程工作区。
