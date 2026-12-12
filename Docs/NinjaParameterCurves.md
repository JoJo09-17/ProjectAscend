# Montage 中给 Ninja 参数 K 帧

在 Montage 的通知轨道添加 **Add Notify State → Ninja Parameter Curves**，拉出曲线播放区间。此通知需要添加在 Montage 本身，使用原生 Branching Point；不用于普通动画 Sequence。

展开 **Parameters**，按 `+` 添加任意数量的参数项：

- **Parameter**：从下拉列表选择 DA 中的浮点参数，例如 `Divergence`、`Speed`、`VeloStrength`、`VeloOffsetX`、`DensityTxtMult`、`BrushSize`。
- **Mode**：`Multiply` 是当前 DA 值乘以曲线；`Add` 是当前 DA 值加曲线；`Override` 直接使用曲线值。不同元素共用动作时建议使用倍率；基础值为 0 的参数可使用 Add 或 Override。
- **Curve**：可直接编辑内嵌曲线，也可指定外部 CurveFloat。横轴 `0..1` 对应通知的开始和结束；纵轴由 Mode 决定。空曲线默认值为 1。

例如 Speed 使用 Multiply，设关键帧 `(0,1)`、`(0.35,2)`、`(1,1)`，表示出刀时加速，然后回到预设速度。动画改变播放速率或暂停时，曲线跟随实际 Montage 位置，不按独立计时器播放。

**Hold Until Montage Ends** 默认开启：通知区间结束后保持曲线末值，在 Montage 开始淡出、被打断或结束时释放覆盖。关闭后在通知区间结束时恢复。跳转到区间之前、死亡、受击、切换动画实例或销毁驱动组件也会清理，不依赖 End Notify 必须送达。

同一参数有多个有效通知时，**Priority** 较大的生效；优先级相同时，后开始的通知生效。不同参数可分别来自不同通知。移除覆盖后会显露仍有效的低优先级通知，全部结束后恢复**当前加载的 DA**，而非开始攻击时保存的旧 DA。切换元素会立即让倍率和加值使用新 DA 的基础值。

通知自动创建角色上的运行时驱动，无须手动挂组件。角色必须已有 FluidNinjaCppComponent。DA 与通知资源均不存储运行时播放状态，可供多个角色共用。

参数列表来自 FluidNinjaPresetAsset 的浮点字段与组件同名浮点字段的交集。新增具备运行时实现的 DA 浮点参数后会自动进入列表，不需要再改通知枚举。纹理、材质、布尔开关、分辨率等结构性设置不通过曲线修改。非法参数名及非有限数值会被忽略。

这些参数影响角色的整张画布。刷子参数仍遵循 Ninja 原有输入路径，不会自动替代 Niagara 自己的粒子密度或尺寸。Speed 使用现有模拟速度计算，但覆盖期间立即同步，不等待 SimSpeedAdjustmentLatency；原有半分辨率压力缓冲模式仍会将 TexelSizeMult 固定为 1。

实现不会重建或清空模拟 RT，也不会重新激活画布中的 Niagara。该功能提供配置入口，不自动修改已有攻击的曲线数值。
