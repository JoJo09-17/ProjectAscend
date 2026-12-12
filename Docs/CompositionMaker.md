# Composition Maker

编辑器道具组合工具，插件目录 `Plugins/AscendComposition`。界面以研究包的 `composition-maker.html` 为基准：三栏、道具卡片、规则面板、独立真实 UE 预览、组合记录和导入导出。物理入口替换为烘焙，不执行 Chaos 模拟。

## 使用

1. 从编辑器 **Tools / Window → Composition Maker · 组合工作台** 打开工具，绑定关卡中的 `AscendCompositionActor`，或创建一个。
2. 设置 Actor 的范围 Box，将底面放在水平地面；只允许绕 Z 轴旋转。Box/Actor 的正缩放调整范围，不拉伸生成道具。
3. 选择组合预设 DA，勾选道具，调整自然程度、数量与规则，点击生成。每次生成保存一个版本，右栏修改不自动改变已有结果。
4. 中央视口采用 UE 操作：左键选择道具；按住右键观察，配合 WASD 移动、Q/E 升降；中键平移；Alt+左键环绕；滚轮推拉，右键+滚轮调整飞行速度。F 聚焦，G 生成，Ctrl+Z 撤销。文字输入期间不拦截普通字母，右键飞行期间不抢占 F。
5. 满意后烘焙为独立 StaticMeshActor，再在关卡中手工精修。烘焙结果脱离生成器管理，后续重生成不会删除或修改它。

## 数据

2026-10-17 树木资产迭代：`Scripts/PrepareCompositionTreeVariants.py` 将已导出的针叶树 B/C 树干与对应树冠合并为完整 Z-up 模型，保留来源并独立导入，复用 SkyGarden 针叶树材质。`Scripts/IterateSkyCityTrees.py` 为当前自然预设加入老橡树、中型针叶树、幼针叶树三个 Prop DA；连同原有阔叶树和高针叶树，共五种树形、9 棵树与4块石头。范围至少1000 cm半宽；草、灌木保持关闭。编辑前组合导出至 `Saved/Composition/SkyCity/BeforeTreeExpansion.json`，旧记录保留。三个种子均13/13，确定性、JSON往返、真实地面Bake及材质槽检查通过。本轮扩展资产与数量，未加入新的树石关系评分器。

- `UAscendCompositionProp`：真实网格软引用、基准旋转和比例、承托矩形、允许的等比尺寸变化、是否启用模型简单碰撞，以及 `MaterialOverrides` 材质覆盖。覆盖数组按 Mesh 材质槽编号对应，空项继承源 Mesh 材质；修改 Prop 不会修改共享源 Mesh。网格先按基准朝向修正，再归一到 XY 居中、最低点 Z=0 的道具空间。自定义承托区域也使用这个空间（cm）。
- `UAscendCompositionPreset`：道具条目、启用状态、数量、Floor/Surface/Any、承托开关、层数、铺满/密集，以及间距、自然程度、候选预算等设置。
- `AAscendCompositionActor`：预设引用、范围、种子、自然程度覆盖、当前版本和全部记录。保存关卡即可保存这些记录；记录内保存尺寸、网格变换、材质覆盖和配置快照，避免旧记录跟随 DA 编辑漂移。关卡预览、独立视口与 Bake 都使用记录内的材质快照。Prop 修改影响下一次生成；需要更新旧记录外观时，显式调用 `RefreshMaterialOverrides`，只更新材质并使受影响记录的缩略图失效，不改变摆放。

右栏直接编辑共享预设 DA，支持事务撤销和保存；其它引用实例在下次生成时读取新的规则。左侧道具库对应该 DA 的 Entries，新增道具时创建 Prop DA 并添加一个条目。三套样例保留相同的五类道具库，未启用项仍可勾选。重置按钮恢复本次打开该 DA 时捕获的参数，不会重载或丢弃其他未保存资产。

## 几何与边界

首版只处理直立姿态、水平承托和绕 Z 旋转。底层在目标关卡查询水平地面（中心与四角采样），上层只使用本组合内明确配置的承托面。地面高度必须接近范围底面；已有桌子、箱子不能自动当作外部承托面。碎裂或有孔洞的地面不属于首版的完整承托保证范围。

生成是确定性候选采样与评分，不进行全局装箱求解。候选按完整轮廓检查范围，生成物用水平 OBB 与高度区间检查重叠；现有关卡静态网格采用保守 bounds 避让，包括实例网格，无游戏碰撞的可见装饰也参与避让。阻挡体积等非网格组件通过静态重叠查询检测，间距同样生效。表面必须完整容纳子物体，不能悬挑。Mesh 的整体 bounds 也保守代表其占用空间，因此首版不会利用桌腿之间或凹模型内部的空隙。

层数统一从地面算：地面 1 层，桌面道具 2 层。预设总上限、条目上限和范围高度同时约束。`Stack` 表示能否承托其他道具；`Place_Full` 尽量利用表面，不保证填满；`FullStack` 增加密集候选，仍遵守碰撞和承托。

随机旋转仅尝试叶节点的小角度 yaw；通过边界、承托、地面和重叠复核才接受。承托着子物体的节点保持姿态。

常用目标为每组不超过 100 个，单次硬上限 350；普通条目上限 100，密集条目 300；记录最多 50 组、合计 5000 个。数量不足显示原因。预算按候选数而不是运行时长限制，保持同配置、同种子、同场景的确定性。

预览不产生游戏碰撞。烘焙默认无碰撞；道具 DA 显式启用时，必须有有效简单碰撞，否则拒绝烘焙并报告，不修改共享源 Mesh。

样例使用项目中真实的桌子、封盖木箱、陶罐、玻璃瓶和书本。源模型朝向通过 Prop DA 校正，源 Mesh 保持原样。自动承托默认取包围盒顶部，适合封闭且顶部近似平坦的物体；开口箱或明显凹面应禁用承托。封盖木箱的盖板略不平，顶部包围盒近似可能留下约 1.35 cm 的局部间隙。

## 外观与灯光

### SkyCity 自然环境测试

`Scripts/SetupSkyCityComposition.py` 保存当前工作后打开 `/Game/Maps/SkyCity/L_SkyCity`，必要时调用 RunDirector 的 `BuildPreview`，并选择 `Composition_SkyCity_Nature`。打开地图后地形预览尚未生成时，重新运行该脚本即可；预览不启动战斗。测试组放在首岛的平坦空地，保持原有 SkyCity LevelVisuals。此组合为可编辑的编辑器预览。

自然预设为 `/Game/Composition/SkyCity/Presets/DA_Composition_SkyCity_Nature`，当前按用户要求只启用平石、立石、阔叶树和针叶树，共 4 块石头与 2 棵树。宽叶草丛、小草簇和低灌木条目已关闭。道具 DA 位于同目录树下的 `Props`；模型和材质取自 SkyCity 现有配置，尺寸、数量与随机缩放均由 DA 维护。后续重复 Setup 保留已有 DA 和 Actor 调整。

`Settings.IgnoredObstacleComponentTags` 可指定允许重叠的背景组件层。自然预设忽略 SkyCityGrass / SkyCityGroundCover / SkyCityReeds，已有树木、岩石和实体碰撞仍参与避让。通用 `CompositionIgnore` 同时支持 Actor 和组件。仅输出 RVT、无碰撞且不在主场景渲染的地表写入网格不作为实体障碍；真实地面仍通过射线采样验证。

2026-10-17 验证：完整目标编译通过，9 项回归通过（空测试世界产生一条无 RecastNavMesh 的 CrowdManager 提示）。关闭新增草丛后，三个真实 SkyCity 种子均生成 6/6，同种子摆放与材质一致；当前选中种子 20261017 的 6 个物体。四类材质、JSON 往返、实际地面上的 Bake 及材质槽验证通过，验证后恢复可编辑预览。报告与场景截图位于 `Saved/Composition/SkyCity/`。验证入口为 `Scripts/VerifySkyCityComposition.py`。

左右道具卡片通过临时 Mesh 副本显示 Prop 的材质覆盖，副本仅在内存中使用。五类样例复用 `/Game/ArtAsset/EchoesDemo/Materials/Instances/` 下已导入、按源 Renderer 绑定核对的桌子、Civ 木箱、瓶子、Civ 陶罐和书本材质实例。现有材质属于贴图驱动的不透明预览材质，未完整重建原 Unity 着色器效果。

专用关卡的 `Composition_LevelVisuals` 使用项目既有 `/Game/LevelPrototyping/Blueprints/LevelVisuals`。在该 Actor 的 `DAList` 配置已有灯光 DA，用 `TimeIndex` 选择当前项；初始化保留用户已有列表与选择，不改写灯光 DA。独立预览使用隔离的 LevelVisuals 实例，跟随当前关卡 LevelVisuals 的 DA 列表、当前索引和 Actor 变换；当前关卡不存在该 Actor 时，沿用蓝图默认配置。灯光、天空光、雾和后处理均由项目 LevelVisuals 的 DA 应用逻辑管理。专用关卡应保持一个环境配置入口，避免额外灯光或后处理叠加。

## 文件与验证入口

JSON 格式 `ascend-composition` v1，单位 cm、Z up，记录 UE 资产引用与最终变换；不兼容网页示例资产格式。导入保留目标 Actor 的关卡位置，恢复局部范围、共享预设的工作参数与记录；丢失模型、规则不符、重叠或承托无效时在修改前拒绝。旧记录按自己的范围快照校验，烘焙时再检查当前关卡。记录缩略图保存在关卡中，JSON 不携带图片；PNG 导出由真实 UE 视口读取。

`Scripts/SetupCompositionMaker.py` 创建三套预设及专用 `/Game/Developers/Composition/Maps/L_Composition`，不改源 Mesh；已有 DA 不被脚本重置。`Scripts/VerifyCompositionMaker.py` 在该专属关卡验证真实资产的种子复现、生成与文件往返，完成后恢复原记录。自动测试前缀为 `Ascend.Composition`，编辑器集成测试会创建空测试世界，应在单独自动化进程中运行。

`Scripts/SetupCompositionAppearance.py` 只维护带本工具所有权标记的五个样例 Prop DA。直接运行脚本或调用 `apply_appearance(False)` 会明确恢复核对过的样例材质，并刷新已有记录的材质快照。Setup 调用 `apply_appearance(preserve_existing=True)`，保留用户已有覆盖数组（包括显式空槽），Prop 初始化标记也保护用户后续主动清空的数组。Setup 仅在专用关卡尚无 `CompositionAppearanceHistoryMigrated` 标记时迁移一次历史记录；成功验证后随关卡保存标记。后续重复 Setup 保留旧记录全文、材质快照与缩略图，不会因 Prop 后续编辑而改变历史外观。该脚本不切关卡、不改摆放或共享源 Mesh，报告写入 `Saved/Composition/appearance.json`。`Scripts/SetupCompositionLighting.py` 复用并验证现有 LevelVisuals 与当前 DA 的组件参数，不重置 DA；报告写入 `Saved/Composition/lighting.json`。

编译前遵守项目约定：`python Scripts/SaveAndCloseEditor.py`，保存确认后正常退出；编译完成重新启动项目。不要在艺术家当前关卡直接执行会创建新测试世界的编辑器自动化测试。

## 本次验证（2026-10-16）

- ProjectAscendEditor Win64 Development 完整编译通过。
- 7 项核心/编辑器自动化通过：OBB、承托、地面、数量/预算限制、确定性生成、安全旋转、JSON 校验、烘焙与删除 Undo/Redo、组件重建、范围缩放和非网格障碍间距。
- 三套真实预设 × 两种自然程度 × 两个种子的 12 组验证通过；含同种子复现、真实资产 JSON 往返、独立 Actor 烘焙，以及测试后重载关卡恢复原记录与预览。仓储 25/25、桌面 16/16；部分工作室组合 15/17，按规则报告空间不足而不强行摆放。
- 独立 D3D12 GPU 自动化 `Ascend.Composition.Viewport.RenderAndExport` 通过：实际 Mesh 改变 125495 个画面像素；导出 802×602 PNG、140×116 缩略图；俯视、包围盒/网格状态和渲染变化、缩略图恢复与 GC 生命周期均通过。导出图片已视觉检查。
- 实际工作台截图已检查并修复按钮缺字符号、预览灯光警告。按用户选择完成自动验证；Windows 窗口激活失败，因此按钮点击、快捷键和文件对话框的完整手工走查尚未完成。

报告保存在 `Saved/Composition/Automation/index.json`、`Saved/Composition/RenderAutomation/index.json`、`Saved/Composition/verification.json`；真实视口导出在 `Saved/Composition/CompositionPreview.png` 与 `CompositionPreviewTop.png`。核心测试可用 NullRHI；GPU 测试需 `-RenderOffscreen` 并移除 `-NullRHI`，否则明确跳过。

## 本次验证（2026-10-17）

- ProjectAscendEditor Win64 Development 完整目标编译通过。
- 使用 D3D12 / RenderOffscreen 的 9 项 `Ascend.Composition` 自动化全部通过，零失败、零警告。`NativeNavigation` 调用真实 UE 客户端输入路径，验证右键观察、前进/升降、中键与双键平移、Alt 环绕/推拉、滚轮、点击选择、失焦、F 聚焦和俯视恢复；测试推进 Slate 时间以正确结束原生相机过渡。
- `RoundTripAndBake` 验证生成后修改 Prop DA 不改变旧材质快照，且预览、JSON、Bake、Undo/Redo 保持快照材质。
- 三套现有真实预设 × 两种自然程度 × 两个种子的 12 组验证通过，覆盖五类道具的实际材质槽、确定性、JSON 往返、15 个实际 Bake 物体的材质。测试后重载恢复 22 个原记录和 17 个当前预览组件。用户改过的数量配置保留；空间不足仍如实报告。
- 五类样例道具绑定原资产对应材质；490 个历史条目只更新材质，位置、范围、种子、记录 ID 和共享源 Mesh 均保持不变。
- 关卡与工作台预览各自使用一个项目 `LevelVisuals` 蓝图实例，187 项灯光/雾/后处理属性与当前 `DA_Lighting_Night` 一致；昼夜 DA 未被改写。
- 重新打开编辑器后连续执行 Setup 成功：第二次修改 0 个 Prop，490 个历史条目的完整快照保持不变；工作台已打开并确认预览仍与光照 DA 一致。
- `RenderAndExport` 导出 802×602 PNG 与 140×116 缩略图，包含 6193 种颜色；隐藏实际道具改变 163727 个像素。灯光图标不参与预览，俯视、网格/包围盒、缩略图恢复和 LevelVisuals 的 GC 存续均通过。导出图已视觉检查，当前沿用夜景亮度。

本轮汇总报告为 `Saved/Composition/Automation/index.json`，材质、光照和真实资产验证分别为 `appearance.json`、`lighting.json`、`verification.json`。上节 `RenderAutomation` 为 10 月 16 日旧报告。按用户选择完成自动验证；本轮未进行人工鼠标手感、按钮和文件对话框的完整走查。
