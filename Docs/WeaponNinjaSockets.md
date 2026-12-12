# 火元素武器 Trace 挂点

打开 `/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl`，在 **Weapon → Ninja** 中配置：

- **Fire Weapon Ninja Trace**：开启火元素攻击期间的武器流体输入。
- **Weapon Ninja Sockets**：武器网格上的 Socket 名称列表，每个有效 Socket 对应一个 Trace 点。支持一个或多个点，最多 24 个不同的有效名称。清空列表即停止武器输入。

目前使用武器上现有的 `Socket`、`Socket_1`、`Socket_2`、`Socket_3`、`Socket_4`。可在 `Katana_sword` 的 Socket Manager 中调整它们的位置，或新增 Socket 后把名称加入 DA 列表。

采样使用实际装备武器组件的 Socket 世界位置，跟随武器平移、旋转和缩放。重复名称自动去重，空名称忽略，找不到的 Socket 跳过并在日志提示，不会回落到武器原点。切换列表顺序、有效点数量或武器组件时会重置轨迹速度历史。

点的大小与强度仍由当前 Ninja 的 Brush Size、Brush Strength 控制；仍只在火元素且攻击／近战技能激活时写入。

原有 Weapon Ninja Samples 数量字段已退出配置界面。Blade Base Offset、Blade Rotation、Blade Length 继续控制近战判定，不再决定这些火焰 Trace 点的位置。此功能不依赖普通 Niagara 条带通知。
