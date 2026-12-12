# Montage 粒子写入主角 Ninja 画布

Montage 通知轨道添加 **Play Niagara to Ninja Canvas**，选择 Niagara System，按需要设置 Attached、Socket Name、Location Offset、Rotation Offset 和 Scale。

- Niagara 必须已经包含共享画布捕获发射器及 `WriteParticlesToPlayerCanvas` 模块，并暴露 `User.NinjaWorldToCanvas` 等画布参数。通知只负责运行时绑定，不会改造任意普通 Niagara。
- **Attachment Target** 默认 `Character Mesh`，沿用原有 **Socket Name**。选择 `Primary Weapon` 后，使用实际主武器组件上的 **Weapon Socket Name**，不是角色骨骼上的 Socket。`None` 表示武器原点；无武器或指定 Socket 不存在时跳过生成并记录警告。
- 要持续跟随武器，勾选 **Attached**；不勾选时只在触发瞬间取武器 Socket 的世界位置和旋转。Location / Rotation Offset 相对所选 Socket。
- **Source Particles Local Space** 必须匹配捕获 Attribute Reader 所读取的源发射器的 Local Space；不是看捕获发射器自身。
- Montage 预览支持已通过 `AscendPreviewWeapon` 配置的预览武器挂载；预览只能检查 Niagara 挂载，实际共享流体画布写入仍需 Play 验证。
- **Max Lifetime** 默认 5 秒，是组件的最长存活时间。循环捕获发射器也会在此时销毁；较长特效需调大。
- 通知会复用角色的 `AscendNinjaCanvasBindingComponent`，缺失时自动创建。在激活 Niagara 前连接主角已有输入 RT，并持续更新画布变换。无需给每个粒子单独添加 Ninja 模拟组件或创建 RT。
- 在 Play 中验证写入；Montage 预览窗口没有游戏主角画布，不适合作为共享画布写入的验收环境。
- 使用 `User.WindField` 的粒子会在首次激活前同步绑定当前风场，避免风场稍后自动发现它时重初始化，导致一次通知播放两波。

已配置 `HellGirl_AM_Manny_Saber_KatanaV02_Light01_01` 的 `NS_AttackKatana_Light001` 通知。
