# LevelVisuals 环境光照预设

资源位于 `/Game/LevelPrototyping/Blueprints`。

- `DA_Lighting_Night`：从当前主工作区 DevelopmentMap 的 LevelVisuals 实例采集的主光、天光、雾和完整后处理参数。
- `DA_Lighting_Day`：沿用相同渲染配置和 Toon 后处理，增加主光和天光强度，调整太阳角度、光色、雾与曝光；可继续按美术需求调节。
- `LevelVisuals`：保留原蓝图组件和图表，父类改为 `AscendLevelVisuals`。

在关卡选中 LevelVisuals，在 Details 的 **Time of Day** 中维护 `DAList`。默认 `[Night, Day]`，`TimeIndex` 为 `0` 时是夜晚，`1` 时是白天；编辑这个索引会立即应用光照。DevelopmentMap 默认保存为 Night。

打开对应 DA，在 Directional Light、Sky Light、Height Fog 和 Post Process 中调整参数。编辑后可点关卡 LevelVisuals 的 **Apply Lighting** 刷新预览。每个 DA 保存独立的完整组件参数，包括太阳旋转、雾的高度和后处理 override 标记。切换会更新渲染组件并重新捕获非实时天光。

Day 与 Night 的 **Sky Light → Cast Shadows** 关闭：在本项目的手绘岩石上，DFAO 会产生硬黑斑和碎片状自遮蔽。此开关仅关闭天光的距离场遮蔽；Directional Light 的投影独立保留，颜色、强度、雾和曝光不随此修正改变。需要重新评估 DFAO 时可在 DA 中打开，不要用全局控制台变量覆盖。既有资源的定点迁移脚本为 `Scripts/FixLevelVisualsDFAO.py`，修改前的 DA 与参数备份保存在 `Saved/LevelVisualsDFAO`。

运行时在 LevelVisuals 引用上调用蓝图函数 `Set Time Index(Index)`。返回 `false` 表示索引越界或对应 DA 为空，此时保持当前索引和光照。`TimeIndex` 与 `DAList` 在蓝图中只读，运行时切换应通过该函数。

需要增加黄昏等时段时，复制一份 DA，修改参数并加入 `DAList`。列表顺序就是切换索引。**Capture Current Lighting** 可将当前组件参数写回选中 DA（仅编辑器），随后保存 DA。

远景草地使用 Two Sided Foliage 材质。Day DA 的 Lumen Final Gather Quality 为 4；项目渲染配置使用 TSR、较稳定的探针历史，并禁用植被像素的短距离屏幕空间自遮蔽。完整 Lumen、风动和场景投影保持开启，其他物体的短距离遮蔽不受这项植被开关影响。自定义引擎的 `JoJoToonEnvironment.ush` 与 `DiffuseIndirectComposite.usf` 对植被间接光采用连续响应，保留强度、饱和度和亮度上限，避免放大 Lumen 噪声；其他物体的 Toon 色阶不变。修改这些着色器后需重新编译变更的着色器。Final Gather Quality 4 会增加 GPU 开销，调低前需重新检查远景草地。

首次生成资源使用 `Scripts/SetupLightingPresets.py`；该脚本会重新写入 Night/Day 的初始参数，后续调参不需要再运行。采集原始 Night 参数的备份是 `Scripts/DevelopmentNightLighting.json`。

验证使用 `Scripts/VerifyLightingPresets.py`；PIE 自动验证将 `Saved/LightingPIEAction.txt` 设为 `auto`，执行 `Scripts/VerifyLightingPresetsPIE.py`，结果写入 `Saved/LightingPIEResult.json`。脚本通过 `Scripts/RunEditorPython.py` 执行；引擎不位于项目相邻目录时，传入 `--engine-root`。
