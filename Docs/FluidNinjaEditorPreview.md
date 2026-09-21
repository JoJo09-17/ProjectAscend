# FluidNinja 组件原地预览

## 当前版本：组件入口（未验证）

### 角色 PIE 补全

角色独立挂载组件现在有自己的运行输入入口，不再依赖 FluidNinjaCppActor 的重叠采集：

- 开启 `Continuous Interaction With Owner Actor`，骨骼模式将 `Continuous Interaction Inclusive Obj Type` 配置为仅 Pawn。
- 在 `Continuous Interaction Bone Names Exact` 中填写真实骨骼或 Socket 名称；空列表不自动采集整副骨骼。可用 `Continuous Interaction Component Names Exact` 筛选角色中的骨骼网格组件，空列表不限制组件名称。
- 连续采集使用稳定 Track ID 和位置差计算速度，并只射线检测绑定的 TraceMesh，避免角色胶囊抢先命中；TraceMesh 需有可用碰撞和 UV。
- `Camera Facing Trace Mesh` 在组件的运行调度入口更新，不再依赖专用 Actor。
- `Show Trace Mesh On Standalone Owner` 默认开启，普通角色组件在 PIE 使用流体输出而非复制配置中的 M_Null。若只驱动外部体积，请关闭此开关以恢复 `Trace Mesh Invisible` 的隐藏语义。专用流体 Actor 保持原显示逻辑。
- 组件 LOD 不再修改普通角色的 Actor Tick 间隔，避免影响角色逻辑。

本轮修改做编译检查，角色动画、输入绘制和相机朝向实际表现由用户在 PIE 验证；不视为全功能对齐验收。

预览设置和运行状态已从 `AFluidNinjaCppActor` 移到 `UFluidNinjaCppComponent`，调度不再依赖专用 Actor。按用户要求，本次仅修改代码与文档，**未编译、未运行验证、未重存蓝图/地图**。需重新编译并重启编辑器才能使用新接口。

### 给角色挂载

1. 在角色/普通 Actor 上添加流体表面的 `StaticMeshComponent` 和 `FluidNinjaCppComponent`（NinjaLiveComponent），无需继承专用流体 Actor。
2. 在 NinjaLiveComponent 的 **Live Generic → Trace Mesh Reference** 指定同一 Owner 上的表面组件。
3. 配置组件的 **Default Preset (Data Asset)**、输出材质、分辨率和解算器。
4. 将角色蓝图放入关卡；选中实例的 NinjaLiveComponent，勾选 **Editor Preview → Enable Editor Preview**。
5. **Editor Preview FPS** 默认 30、范围 1–60；**Editor Preview Brush** 是独立的圆形运动 UV 测试笔刷。

预览仍在原组件和原 TraceMesh 上运行，不创建替身、不隐藏 Owner。多组件分别维护预览状态，不能同时驱动同一个 TraceMesh。

### TraceMesh 绑定

- 显式 `Trace Mesh Reference` 优先，仅允许同一 Owner 的 StaticMeshComponent。
- 未指定时使用有效的既有 `TraceMeshComponent` 绑定，兼容专用流体 Actor。
- 否则仅查找名称为 `TraceMesh` 或具有 `TraceMesh` Component Tag 的唯一 StaticMeshComponent，不随意选择角色其他网格。
- 缺失或多个候选时不启动预览，请显式指定。游戏初始化也复用相同解析逻辑；角色游戏交互采集不由预览开关替代。

当前支持的是**关卡编辑器世界**，不包含角色蓝图资产编辑器的独立 Preview World。第一输出表面、保存清理及 PIE 隔离的范围保持不变，体积烟雾和外部输出链未扩展。

原 Actor 预览字段已移除；旧示例保存的 Actor 开关不会自动迁移，需在 NinjaLiveComponent 上重新开启。原有流体 DA 不变。

下面是旧 Actor 入口的历史记录，不作为本次组件版本验证证据。旧 `VerifyFluidNinjaEditorPreview.py` 和 `InspectFluidNinjaEditorPreview.py` 仍访问 Actor 预览字段，不适用于新接口；本次未运行它们。

---

# 历史记录：Actor 入口（已被组件入口取代）

## 开启

1. 在关卡里选择 C++ 版 FluidNinja Actor（如 BP_Level01_NinjaLive1_Cpp）。
2. Actor Details → **Editor Preview → Enable Editor Preview**。
3. 勾选开关时自动开启该关卡视口 **Realtime**；之后可用 Ctrl+R 停止刷新。重新打开已启用预览的地图时也需保持 Realtime 开启。无需 Play / Simulate。
4. **Editor Preview FPS** 默认 30，可设 1–60。关闭预览或关闭 Realtime 会释放临时模拟资源，Actor 本身不变。
5. **Editor Preview Brush** 默认开启：用圆形运动的测试笔刷注入流体，便于没有角色交互时观察反馈。它只用于编辑器预览，不进入游戏；不需要测试输入时关闭它。

专用演示地图：`/Game/FluidNinjaLive/Cpp/EditorPreview/NinjaLive_EditorPreview`。

## 行为

- **原 Actor 原地预览**：编辑器 Tick 直接驱动原 NinjaLiveComponent，RT 和输出 MID 绑定原 TraceMesh；不 Spawn 替身、不隐藏原 Actor，也不复制蓝图执行构造脚本。
- 复用当前组件的 DA、解算器、模拟精度、分辨率和第一输出材质；可直接选择原 Actor/组件进行调整。
- 启动前记录 FluidNinja 参数及 TraceMesh 的材质、变换、碰撞和显示状态。参数备份是不注册到世界的 Transient 数据对象，不参与模拟。RT 与 Niagara Painter 为临时运行资源。
- 编辑 Actor、组件或 DA 属性前先恢复作者配置，再应用编辑，随后重新初始化模拟；因此调整会生效并保留，已有流体状态会清空。
- 保存地图前释放预览资源、恢复作者配置，保存后按开关重建；进入 PIE 前同样清理并暂停，退出后恢复。地图切换、Actor 删除、模块卸载也清理预览状态。
- 非 Realtime 视口不持续计算。卡顿时不无限补帧，避免编辑器恢复后长时间阻塞。
- 多视口布局中，只要当前世界还有一个 Realtime 视口就继续预览；全部关闭 Realtime 才停止。UE 的后台省资源设置也会暂停预览，回到编辑器后恢复，不需要禁用此设置。
- 默认开关为关闭，不会自动让正式关卡里所有模拟占用 GPU。仅演示地图启用了预览。

## 第一版范围

- 预览的是 **第一输出材质的流体表面**，即使原配置隐藏 TraceMesh，也在原 TraceMesh 上展示第一输出；停止后恢复该组件原显示状态。不改变 Actor 级别的编辑器隐藏状态。
- 不向其他 Actor 的标签目标赋材质，不修改全局 Material Parameter Collection，不驱动外部 Niagara 输出。
- 不代替角色/骨骼/鼠标碰撞交互测试；这里使用独立 UV 测试笔刷。相机朝向和角色距离/可见性 LOD 也不等同于游戏运行。
- 独立体积烟雾组件、第二/第三输出几何和其他外部展示链仍需 PIE 验证。不能把表面预览当成完整教程场景的等价结果。
- 编辑器预览调度与运行时 Niagara/Latent Tick 时序不同，不用于性能基准或逐帧数值等价验收。
- 仅 C++ Actor 支持此开关，原版 Blueprint 对照不改。

## 验证与代码

- 实现：`Plugins/FluidNinjaCpp/Source/FluidNinjaCpp/Private/FluidNinjaEditorPreview.cpp`；WITH_EDITOR 隔离，UnrealEd 依赖仅用于 Editor target。
- 界面字段使用 WITH_EDITORONLY_DATA，运行状态为 Transient。
- 原地预览编译记录：`Saved/FluidNinjaMigration/EditorPreviewInPlaceBuild.log`。
- GPU/开关/保存/PIE/Realtime/重新加载测试：`Scripts/VerifyFluidNinjaEditorPreview.py`，结果 `Saved/FluidNinjaMigration/editor-preview.json`。
- 演示地图需在独立 commandlet 中准备（`Scripts/PrepareFluidNinjaEditorPreview.py`），不能在交互编辑器中复制一个仍处于加载状态的 World 后立即重复加载它。

### 实测结果（2026-09-15）

- ProjectAscendEditor Win64 Development 编译成功。
- 原地预览自动测试 `status=passed`：未进入 PIE 时原组件 InitDone、密度 RT 非零且随时间变化，原 TraceMesh 使用该组件 MI_Output；Actor 总数不变且未隐藏，Tick 未弄脏已保存地图。
- 关闭开关释放公开 RT 并恢复原组件参数及材质；保存时清理，保存后恢复；PIE 只包含原有关卡 Actor，运行组件正常初始化，退出后编辑器预览恢复。
- 全部视口关闭 Realtime 后预览停止；重载地图保留开关且无替身 Actor。
- 修改原组件 ResolutionX 后新 RT 使用新分辨率，停止预览不会撤销用户编辑；测试恢复原分辨率、保存后模拟正常恢复。
- 自动测试临时关闭后台 CPU 限速以便在后台采样，结束恢复原值，不保存用户偏好。此次验证是 GPU 缓冲与生命周期测试，不代表所有预设和外部展示链的视觉等价验收。
