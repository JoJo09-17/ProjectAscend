# 元素结晶与 Ninja 画布

在 `/Game/Combat/Elements/DA_Elements` 的 `Elements > Ninja > Canvas Styles` 中按元素添加条目。
如果角色 Elements 组件指定了其他 Profile，配置该 Profile。

- Preset：FluidNinjaPresetAsset 类型的 DA。
- Output Material：Ninja 输出材质或材质实例资产，须支持 Ninja 的 DensityBuffer / VelocityDensityBuffer 等输入；不能传运行时 MID。
- Clear Simulation：默认开启，切换时清空旧密度和速度。关闭则保留模拟内容，并立即用新材质显示。

选择结晶成功后自动应用。缺少条目或 DA / 材质未填全，恢复首次切换前角色的默认 DA 和输出材质。
未配置任何条目时保持原有效果；不提供元素素材占位替代品。

蓝图接口：
- Ninja 组件 `Apply Runtime Preset(Preset, Output Material, Clear Simulation)`：两项资产必填，返回是否接受切换。在延迟初始化之前调用也支持；仅支持普通 SmokeFire 画布，不切换到独立 SideViewWater 求解器。
- Elements 组件 `Refresh Canvas Style()`：重新应用当前元素配置，供 PIE 期间调整 DA 后刷新。
- `Set Element Profile`：更换元素配置并刷新当前画布。

DA 会刷新模拟参数、纹理绑定；输出材质会创建新 MID 并绑定原有模拟缓冲。
共享 Niagara 输入 RT、内部 RT 对象、画布 Transform 和 FaceCamera 状态保持不变。
外部 Niagara 不会因为刷新材质而被重启。清空时会清理共享输入 RT 中等待消费的旧笔触。
颜色仍是整张画布的统一输出风格，不实现同画布不同粒子的独立元素颜色。

验证：`python Scripts/RunAscendTests.py Ascend.Combat.Elements`。
CanvasSwitch 用两个现有输出 MI 作为测试数据，覆盖结晶选择、参数/材质切换、共享 RT 身份、绑定、默认回退、启动前选择。测试不修改资产配置。
