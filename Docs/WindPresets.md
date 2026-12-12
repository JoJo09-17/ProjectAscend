# 风场 Motor 与 Niagara 预设

在内容浏览器中打开 `/Game/Combat/Wind/Actors`，把下列 Blueprint 直接拖进关卡。
Motor 组件的本地 X 轴是定向风和涡旋的轴向；`BP_WindVortex` 已将此轴朝上，使默认放置的涡旋沿水平场旋转，Niagara 外观保持直立。修改物理效果时编辑对应的
`/Game/Combat/Wind/Motors/DA_*`；修改视觉效果时编辑 Blueprint 内的 Niagara 组件或
`/Game/Combat/Wind/FX/NS_*`。

- `BP_WindBreeze`：900 cm 球形弱风，强度 260；低密度飘尘。
- `BP_WindJet`：盒形风道半范围 900 × 220 × 220 cm，强度 1050；带位置速度叠加，适合移动的喷风挂点。
- `BP_WindVortex`：650 cm 球形涡旋，强度 850；高密度旋尘。
- `BP_WindBlocker`：盒形阻挡半范围 400 × 90 × 350 cm，无可见粒子；旋转 Actor 调整方向，通过 Profile 的 BoxExtent 调整尺寸。
- `BP_WindBurst`：520 cm 球形径向爆发，强度 1300；默认关闭。技能触发时设置 `Motor.bEnabled = true` 并对 Niagara 组件调用 `Activate`，按技能时长设置回 `false` 并调用 `Deactivate`。

Niagara 资产可以独立用于技能或关卡：`NS_WindJet`、`NS_WindBurst`、`NS_WindSwirlDust`。
它们从项目已经导入的风系和沙尘 Niagara 复制，源资产保持不变；Blueprint 上的沙尘
`User.SpawnRate`、`User.CurlNoiseStrength`、`User.ParticleVelocity` 做了微风与涡旋两组覆写。
Motor 负责向风场注入速度，配套 Niagara 负责可见效果；这些粒子目前不从风场 Volume 采样。

同一批 Motor 也会自动写入附近的 NinjaCpp SmokeFire、SimplePainter 和 SideViewWater 实例。无需逐个绑定预设；在 Ninja 组件上用 `bReceiveWindMotors` 排除某个实例，分别用 `WindPainterVelocityScale`、`WindWaterForceScale` 调整响应。`r.Wind.Ninja 0` 可临时关闭全部 Ninja 注入。
Ninja Painter 默认响应倍率为 `0.005`。播放 PIE 时组件的 `bEnabled` 控制 Motor 是否写入；Ninja 本身启用“不可见时暂停”的话，只有进入视野才会继续模拟。

要重建资产：`python Scripts/RunEditorPython.py Scripts/SetupWindPresets.py`。
要验证 Profile、组件绑定、粒子参数和 World 注册：
`python Scripts/RunEditorPython.py Scripts/VerifyWindPresets.py`。
