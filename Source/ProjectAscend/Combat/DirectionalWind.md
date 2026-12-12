# Directional Wind

在任意角色 Montage 的 Notify 轨道添加 Notify State → **Directional Wind**，拖动开始和结束位置控制风的持续时间。角色使用现有 WindOutput 组件，无需再添加配置组件；不依赖技能阶段，也不依赖角色的骨骼运动风 DA。

- **Motor Profile**：引用 `AscendWindMotorProfile` DA，类型必须为 `Directional`。DA 配置 Strength、Shape、Box Extent / Radius、Edge Falloff 和 Strength Curve。
- **Direction**：方向向量，自动归一化。`(1,0,0)` 为前方，`(0,0,-1)` 为下方。
- **World Space Direction**：开启时采用世界方向，关闭时方向随角色旋转。
- **Offset**：风源相对角色的局部位置偏移，单位 cm。
- Box 的局部 **X** 轴沿风向，Box Extent 为半尺寸。下冲风柱可用 `(350,220,220)`，表示纵向总长 700 cm、横向总宽 440 cm。

Saber 示例：`AM_Manny_Saber_Skill1_04` 上 0.02–0.18 秒，Direction `(0,0,-1)`、World Space Direction 开启、Offset `(0,0,100)`。引用 `/Game/Combat/Wind/DA_DirectionalWind_Downward`，默认 Strength 为 12000。旋转阶段保留原聚拢风。

这是供 GPU 风场、烟雾等消费者使用的单向风源。伤害和敌人击退仍由各自战斗配置控制。Notify 结束、Montage 被替换、取消、受击或死亡时会清理对应风源；旧 Montage 的结束回调不会清理新窗口。多个不同窗口可以叠加，运行时数据不存放在共享的 Notify 对象中。

验证：2026-09-26 编译通过；`Ascend.Combat.Wind.DirectionalWind` 覆盖方向、独立窗口、过期回调、动作风共存及取消清理。战斗回归 24/25 通过，已有 Dummy 的 NullRHI 特效断言仍失败。实际 PIE 中 `SaberAreaPIE.json` 为 passed，确认旋转聚拢、最后一击世界向下风，以及结束后无 Directional Wind 残留；敌人原有向外击退保持 900 cm/s。风场视觉强弱仍可通过 DA 试玩调节。
