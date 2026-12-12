# 普通 Niagara 条带挂载武器

在 Montage 的通知轨道添加 **Add Notify State → Play Niagara on Weapon**，拉出需要生成刀光的区间。

- **Niagara System**：选择普通 Ribbon Niagara。
- **Socket Name**：填写武器网格的 Socket，例如 `Trail_Base`。留空使用武器组件原点。该名字不是角色骨骼名；找不到时会记录警告并跳过生成。
- **Location Offset / Rotation Offset / Scale**：调整相对武器 Socket 的变换。
- **Tail Lifetime**：停止发射后最长保留时间，默认 3 秒；应大于粒子的剩余寿命。

通知从 MeleeCombat 的 `GetWeaponVisual()` 获取实际主武器，因此兼容 Weapon Attachments 配置里的静态网格和骨骼网格，不需要手动添加角色组件。通知是 Montage 原生 Branching Point。

HellGirl 的 Gameplay 网格配置了 `AscendPreviewWeapon` 预览 Socket，并使用 DA_Saber_HellGirl 第一个 Weapon Attachment 的网格和完整偏移。动画／Montage 预览会显示这把武器，新通知也可挂到它上面播放条带。预览网格需选择 `SK_HellGirl_Saber`；配置后已打开的资源编辑器可能需要重新打开。以后更改武器配置，可调用 `AscendWeaponNiagaraNotify.ConfigurePreviewWeapon` 同步并保存网格。此预览附加资产不会在游戏中再生成一把武器。

区间结束、Montage 淡出／中断、受击／死亡、动画实例改变或武器更换时停止发射。已有粒子按 Niagara 的生命周期消退，到 Tail Lifetime 仍未结束则强制清理。Niagara 的 Inactive Response 应设为 **Complete**；设为 Kill 会立即消失。循环 Spawn Rate 可用于区间内连续生成。

拖尾通常使用 **World Space**：新粒子从移动的武器 Socket 出生，旧粒子留在世界中。Local Space 会让整条拖尾一起跟武器旋转。此通知只负责挂载，不修改粒子模块、渲染器或空间设置。

它是普通 Niagara 播放通知，没有 Ninja Canvas 写入功能；也不会自动给普通 Ribbon 传刀根、刀尖参数。如果粒子资产有这类自定义输入，需要另行配置。现有 Socket 可直接用于挂载，无须两端都填写。
