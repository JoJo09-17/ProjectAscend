# FluidNinja C++ 集成到 ProjectAscend

迁移日期：2026-09-15。来源：`D:/JoJoEngine/FluidNinjaLIVE/FluidNinjaLIVE`。
本轮只迁移当前实现，不实施优化；全功能效果等价仍未完成最终验收。

## 入口

- 插件：`Plugins/FluidNinjaCpp/FluidNinjaCpp.uplugin`；Runtime 模块保留 `FluidNinjaCpp` 名称，兼容已有 `/Script/FluidNinjaCpp` 蓝图父类引用。
- C++ 版本蓝图：`/Game/FluidNinjaLive/Cpp/Level01/BP_Level01_<Case>_Cpp`，共 11 个示例配置。
- 全示例对照地图：`/Game/FluidNinjaLive/Cpp/Comparison/NinjaLive_BP_vs_CPP_AllCases`。Play 后使用原画廊方向键切换示例，原版左侧、C++ 右侧。
- 原版教程：`/Game/FluidNinjaLive/Tutorial/Levels/NinjaLive_Level01_NewIntro_LIVE18`。
- 新功能接入正式关卡时，先放置所需 C++ 蓝图并按其预设配置交互；本次不向 DevelopmentMap 添加 Actor、不改战斗/角色和 GameMode。

## 迁移范围

- 运行时代码迁入独立项目插件，保留原 API 和参数；只替换模块启动入口为空实现，排除 `FluidNinjaPerformance.cpp`、`FluidNinjaCppRuntimeSmoke.cpp` 自动采集/测试入口。
- 保留 `FluidNinjaComparisonRig` 供对照地图使用。`FluidNinjaCppVolumeSmokeComponent` 是运行时体积烟雾组件，不是测试入口，正常保留。
- 完整 `Content/FluidNinjaLive`：2001 个文件，553,262,620 字节，包含原版材质/纹理/Niagara/预设/示例和 C++ 蓝图/画廊/隔离测试地图。完整保留原 `/Game/FluidNinjaLive` 路径，避免迁移引入软引用重定向。
- 未复制源项目 Binaries、Intermediate、Saved、30GB trace、FluidNinjaAudit 编辑器审计模块或旧自动化任务。
- 启用 Niagara、NiagaraFluids、ChaosVehiclesPlugin，后两项用于保留的原版示例依赖；没有为此启用 Bridge。

## 最小配置合并

- `ProjectAscend.uproject` 启用 FluidNinjaCpp 插件。
- DefaultEngine.ini 新增 `FluidTrace`：ECC_GameTraceChannel1，默认 Ignore，Trace 类型。迁移前目标未定义自定义通道，没有占用冲突。
- 启用 `bSupportUVFromHitResults=True`，供 FindCollisionUV 处理旋转/自定义网格 UV；会影响碰撞数据构建及内存，需要正式打包时重新 cook，不复用旧碰撞缓存。
- 不复制源项目 DefaultEngine.ini/DefaultInput.ini，不覆盖正式渲染、输入、启动地图或已有配置。目标原有脏文件保留。

## 验证

- ProjectAscendEditor Win64 Development：编译成功，16 actions，约 72 秒；无流体模块/渲染管线编译错误。
- 源资源与目标资源逐文件 SHA256 相同；2020 个复制文件（2001 资源 + 19 源文件）的清单保存在 `Saved/FluidNinjaMigration/files.json`。新模块入口和插件描述单独新增。
- 编辑器依赖/蓝图/PIE 检查通过：11 个 C++ 蓝图及其生成类加载成功，11 组对照 Actor 绑定完整，对照地图 178 个递归依赖包无缺失；两次运行状态检查中，11 个原生 Actor 均 InitDone=True，已创建 2–5 个 RenderTarget 并绑定 Niagara Painter。脚本已结束 PIE，编辑器保留对照地图。证据见 `Saved/FluidNinjaMigration/validation.json`。
- 原版对照 Actor 初始化期间有 Niagara 参数名未找到的告警（NinjaVelocityDensityBuffer/NinjaPressureDivergenceBuffer）；不将上述初始化检查冒充所有输出视觉无误或零告警验收。
- 全包扫描发现源工程已存在的 3 条旧 Sedan 缺失引用：Sedan_AnimBP、Sedan_BackWheel、Sedan_FrontWheel；源目录只有对应 Chaos 版本。本次不擅自重写车辆示例引用，验证脚本单独检查对照地图的递归依赖，防止遗留告警掩盖本次迁移缺失。车辆示例不是本次运行验收范围。
- 构建日志：`Saved/FluidNinjaMigration/EditorBuild.log`；初次扫描日志：`Saved/FluidNinjaMigration/EditorValidation.log`；交互验证日志：`Saved/FluidNinjaMigration/EditorValidationLive.log`。
- 此次不是 Shipping/cook 全量验证，也不是多角色交互/所有材质视觉等价验收。正式工程渲染配置与基准工程不同，不直接套用旧性能数字。

## 后续优化

编辑器无需 Play 的 C++ 表面预览已支持：参见 [Editor Preview 使用说明](D:/JoJoEngine/ProjectAscend/Docs/FluidNinjaEditorPreview.md)。

预设已转换为 DA：参见 [Data Asset 使用说明](D:/JoJoEngine/ProjectAscend/Docs/FluidNinjaDataAssets.md)。原 DT 保留供原版蓝图对照，C++ 示例使用 DA。

见 [优化待办](D:/JoJoEngine/ProjectAscend/Docs/FluidNinjaOptimizationBacklog.md)。先固定本项目基线和同相位效果检查，再处理冗余查询、GPU Pass 和纯数据并行。

## 维护与撤回

迁移脚本 `Scripts/MigrateFluidNinja.ps1` 遇到目标已有资源/源代码会停止，不覆盖重复运行。后续更新需比较差异，不直接再次整目录覆盖。

若不启用此系统，先从正式关卡移除其引用，再禁用插件；已有 C++ 蓝图引用会因模块未加载而失效。删除资源前应做引用检查。撤回配置只移除本次添加的 FluidTrace/碰撞 UV 条目，保留其他任务和正式项目改动。
