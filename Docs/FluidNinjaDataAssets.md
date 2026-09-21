# FluidNinja DT → DA

2026-09-15。正式工程 ProjectAscend；本次只转换预设存储与引用，不做性能优化或改解算流程。

## 使用

- 默认预设：`/Game/FluidNinjaLive/Presets/DA_NinjaLive_Default`。
- 原 DT 同目录新增同名 `DA_` 资源，共 344 个；Tutorial/Misc、UseCases/016_Caustics 等分散目录同样转换，没有只处理 Presets 主目录。
- 类型：`FluidNinjaPresetAsset`（UDataAsset）。在 Content Browser 中可创建 Data Asset 并选择该类型；推荐复制现有 DA 后调整。
- C++ Actor 的 NinjaLiveComponent → Live Generic → **Default Preset (Data Asset)** 选择 DA。
- 原 `DefaultPreset` DT 字段是兼容入口。两者同时设置时 DA 优先；本次转换的 C++ 蓝图/实例已清空 DT 字段。
- 在编辑器修改 DA 后重新 Play 加载。运行时切换：先设置组件 `DefaultPresetAsset`，再调用 `InitializeSimulation` 完整重建/清空模拟；不要以 `ResetSimulation` 代替加载，后者只清缓冲。
- `LoadPresetAsset` 只应用预设变量/纹理输入，供明确管理初始化流程的代码使用，不自动重建所有材质和缓冲。

## 数据结构

- 33 个 double 参数，按 Brush、Velocity、Density、Simulation 分组，保留 C++ 原加载器逐项缺省值。
- EraserMode 为 bool，MetaData 为多行文本。
- DensityTexture / VelocityTexture 是可选择的 UTexture2D 引用，不依赖运行时拼 DT 相对路径。
- `AdditionalValues` 保留原版额外字段（例如 Contrast、Shading、ParticleTemplate）。当前 C++ 加载器之前未消费的字段仍只保留数据，不因转换擅自新增功能。
- `OriginalRows`、`SourceTablePath`、`SourceDirectory` 用于迁移追溯。SourceTablePath 是字符串，不是硬/软 DataTable 对象引用。
- 未编辑时保留原行字符串、行缺失情况及 PresetMap；已编辑的明确类型字段覆盖对应的运行时值。OriginalRows 是来源快照，不会被实时编辑同步改写。
- DensityTemplate/VelocityTemplate 的旧字符串作为来源记录保留；实际纹理以 DA 的纹理字段为准。

## 兼容行为

- `UseRenderTargetAsInput` 开启时，仍跳过预设中的 DensityTxtScale/OffsetX/OffsetY，不覆盖现有 RT 输入布局。
- 组件 OverwritePresetDensityInput / OverwritePresetVelocityInput 优先于 DA 纹理。
- 密度纹理为空时仍使用 T_Black；速度纹理为空时仍使用原来的空值行为。
- 新原生实例没有显式 DA/DT 时，初始化尝试加载 DA_NinjaLive_Default。正式烘焙请显式给蓝图/组件指定 DA，确保所选资源进入 cook；本次 12 个蓝图均已显式绑定。
- C++ 模块原默认 DT 引用已移除。未转换旧内容仍可走 DT 兼容加载，原版 Blueprint / Preset Manager 仍使用 DT，未重写其编辑器 UI。

## 转换与检查结果

- 编译：ProjectAscendEditor Win64 Development 成功。
- 344 个 DA；12 个原生 Actor 蓝图（通用 BP + 11 个 Level01 配置）；15 张含原生 Actor 的 Cpp 示例地图已改绑。纯 Reference 地图不保存。
- 首次转换逐预设检查原始行、33 数值、布尔、元数据、纹理与 PresetMap。
- 新进程再次验证 344 × 2 = 688 次 DT/DA 加载结果，覆盖 UseRenderTargetAsInput 开/关；蓝图与地图中的 DA 引用落盘后正确，旧 DT 字段为空。
- 验证了新建 DA 的数值/布尔修改、纹理选择、空密度回退和组件纹理覆盖。
- 344 个原 DT 文件 SHA256 与迁移基线一致，零修改；原版蓝图未改绑，原始工程未修改。
- PIE 检查通过：11 个原生 Actor 实际 LoadedPresetAsset 与 DefaultPresetAsset 一致且 LoadedDataTable 为空，初始化、RenderTarget 与 Niagara Painter 绑定正常。证据见 `Saved/FluidNinjaMigration/validation.json`。
- 不等于 Shipping/cook、原版预设管理器 DA 支持或所有视觉效果等价验收。

## 文件

- 类型/加载器：`Plugins/FluidNinjaCpp/Source/FluidNinjaCpp/Public/FluidNinjaPresetAsset.h`、`Private/FluidNinjaPresetAsset.cpp`、`Private/FluidNinjaCppComponent.cpp`。
- 转换：`Scripts/ConvertFluidNinjaPresetsToDA.py`，由 Unreal Python 执行。遇到已有 DA 不重新导入覆盖，验证失败会停止，避免覆盖后续手工修改。
- 只读验证：`Scripts/VerifyFluidNinjaDataAssets.py`；PIE：`Scripts/VerifyFluidNinjaMigration.py`。
- 对应表：`Saved/FluidNinjaMigration/data-assets.json`；新进程报告：`data-assets-verified.json`。
- 日志：同目录 `DataAssetBuild.log`、`DataAssetConversion.log`、`DataAssetVerification.log`、`DataAssetPIE.log`。
- 转换前 Cpp 资源备份：`Saved/FluidNinjaMigration/BeforeDataAssets/Cpp`。只在检查当前修改后按需恢复，不整目录覆盖用户后续改动。

原包车辆/旧输入映射/Niagara 初始化告警沿用迁移说明，本次未修改正式战斗输入映射来消除旧演示角色告警。
