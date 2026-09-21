# 能量球写入主角 Ninja 画布

`DA_EnergyDrop.OrbNiagaraSystem` 使用 `/Game/FluidNinjaLive/FluidProjectile/NS_Bonfire_Projectile`。
该系统的采集发射器调用同目录的 `WriteParticlesToPlayerCanvas`；原版共享采集模块保持不变。

原故障有两层：采集网格围绕每个 Niagara 组件自身建立，导致所有能量球落在 RT 中心；源粒子是 Local Space，但采集发射器是 World Space，原模块按采集发射器的 LocalSpace 判断，漏掉了源粒子的世界变换。

修复后的坐标链为：源粒子局部位置 → 能量球 Niagara 组件的完整世界变换（含缩放）→ 沿相机视线与主角 TraceMesh 平面相交 → TraceMesh 局部坐标 → 网格 UV。深度和笔刷尺寸也使用转换后的世界位置。RT 写入关闭原本的 UV 翻转，笔刷逐像素裁剪，避免边缘越界。

`AAscendEnergyOrb` 仅在使用带 `User.NinjaWorldToCanvas` 的系统时启用 Tick，在 PostUpdateWork 更新参数，并使 Niagara 排在更新之后。绑定主角实际的 `FluidNinjaCppComponent.InputRenderTarget`，不硬编码 RT 资源路径。

画布未初始化、暂停／禁用、缺少有效输入 RT、球体不在画布局部 XY 范围或距离画布平面过远时，立即停用采集。深度范围取画布最大边长的一半。重新进入有效范围时恢复。吸收完成后立刻停止输入，由流体模拟保留消散尾迹。粒子系统没有宿主传入有效画布时，默认禁止写入。

当前专用模块针对本资源的 Local Space 源粒子；源粒子的原有形状、运动和高度偏移保留。若日后将源发射器改为 World Space，需要同步调整专用模块的源位置转换。

维护与验证：

- `python Scripts/RunEditorPython.py Scripts/SetupProjectileCanvas.py` 重建／更新专用接线并保存。首次操作前的系统与 DA 备份在 `Saved/ProjectileCanvas/BeforeFix`。
- `InspectProjectileCanvas.py` 输出图接线与运行时画布信息。
- `VerifyProjectileCanvas.py` 在 PIE 中读取 `Saved/ProjectileCanvas/action.txt` 执行动作。`isolate` 临时停用其他 Bonfire 写入者；`freeze` 暂停流体消费方便 GPU 回读；退出 PIE 恢复正常场景。不得保存测试世界。
- 2026-09-20 Development 编译通过；`Ascend.Energy` 的 Drop、Defaults、Absorb 共 3 项通过。
- GPU 回读通过 8 种情形：正向／反向偏移、越界、重新进入、主角移动、镜头旋转、多球并存、吸收结束。详见 `Saved/ProjectileCanvas/verified.json` 与对应 `*_final.json`。
- 两个能量球在同一 RT 中形成两个独立密度区域；越界及吸收结束后密度为零。实机截图见 `Saved/Screenshots/WindowsEditor/HighresScreenshot00000.png`，青色调试球标示能量球 Actor 位置。
# Shared Ninja input protocol

The player and all participating Niagara systems share the original `RT_Bonfire`.
Projectile capture uses the stock `WriteGridToRenderTargetBasic` encoding. There is
no projectile-only RT or signed-output writer module.

In the engine `NiagaraDataInterfaceRenderTarget2DTemplate.ush`, only the Ninja
`AccumulateOnWrite` branch subtracts `(0.5, 0.5)` from incoming RG before adding it.
B density and alpha keep their existing additive behavior. The shared RT is cleared
to zero after consumption. Non-Ninja overwrite behavior is unchanged.

The consuming player canvas enables `SignedVelocityRenderTargetInput`; the composite
material decodes RG as `2 * RG` instead of legacy `2 * RG - 1`. All writers sharing
this RT must use the standard midpoint-encoded module output and the Ninja emitter
flag. A consumer of Ninja accumulated input must enable this matching decode mode.
Legacy non-accumulated inputs keep the default false setting.

`SetupProjectileSignedVelocity.py` now configures this shared protocol; the older
`SetupProjectileCanvas.py` also invokes it. The mistakenly created private RT and
signed writer module were removed after confirming they had no referencers.

2026-09-20 shared-input regression: a stock NS_Bonfire test actor and three projectile
orbs wrote into the same RT_Bonfire. Empty-pixel RG remained exactly zero, local density
was nonzero, and positive and negative velocities remained present. Final screen
inspection showed local flames without the large rectangular border artifact in this
run: Saved/Screenshots/WindowsEditor/HighresScreenshot00003.png. Test actors existed
only in PIE and were discarded on exit. Development editor build passed.
