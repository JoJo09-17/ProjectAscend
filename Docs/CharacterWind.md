# 角色动作速度风场

`WindOutput` 持续读取角色完成求值后的骨骼和装备武器变换。相邻帧的采样点世界位置差除以实际动画帧时间，得到 cm/s 的 motion velocity；武器的中段、刀尖采样点也包含转腕造成的切向速度。角色移动、转身、挥刀、闪避都能写入风场，不需要 Montage 或风 Notify。

## 角色 DA

`/Game/Combat/Wind/DA_PlayerWindOutput` 配置 `MotionSources`、总速度倍率 `StrengthScale`、最小运动速度、最大速度和瞬移/长帧保护。当前配置为 pelvis、双手、双脚、武器中段、刀尖，共 7 个点。

- 骨骼点使用 `Bone` 和骨骼空间的 `LocalOffset`。
- 武器点开启 `bUseWeaponTransform`，`LocalOffset` 相对实际装备的武器组件。武器不存在或不可见时不采样。当前 Katana 刀身沿武器本地 +Z，采样点为 Z=35、90 cm；换武器形状时需调整。
- `VelocityScale`、`RadiusScale` 可独立调节每个点。速度阈值在输出倍率之前判断，抑制 Idle 微动；超过最大速度时截断。
- 相邻帧角色位移超过 `TeleportResetDistance`，或帧时间超过 `MaximumSampleDeltaTime` 时，只记录新位置，不注入本帧，避免瞬移拖出一条风带。

### 连续过渡

- `VelocitySmoothingRate` 控制速度和方向的指数平滑，当前角色 DA 为 8/s（约 0.29 秒达到恒定目标的 90%）；0 允许原始速度。`VelocityReleaseRate` 单独控制停手收尾，默认 6/s（约 0.38 秒衰减到 10%）。
- `MinimumSpeedBlendRange` 默认 60 cm/s，在 `MinimumSpeed` 之上平滑进入有效速度，避免阈值附近一帧有风、一帧无风。
- 连招和多段技能切换只清理旧 Notify 风源，保留骨骼/武器的速度历史；不会每段重新归零。正常退出 combat-only 状态时，余量在最后写入位置衰减，不随之后的走路拖出新的风带。
- 闪避取消、受击、死亡、显式 `StopAllWind` 和瞬移仍清除旧风源/历史；已写入体积的风继续由现有模拟处理。风输出不修改角色移动锁、伤害窗口或动画衔接。
- `python Scripts/RunEditorPython.py Scripts/TuneCharacterWindTransitions.py` 一次性迁移七个角色 DA；再次运行保留后续手工调整。

验证：`Ascend.Combat.Wind.DirectionalWind` 覆盖普通收尾、连段速度历史、换向、30/120 FPS 一致性、瞬移/长帧保护及取消、受击、死亡清理。MixedCombo、RushSkill、ContinuousSweep、Enemy.HitReaction 回归通过。`python Scripts/VerifyCharacterWindTransitionsPIE.py` 在临时 PIE 角色上播放相同攻击动画，对比原始与平滑手部速度并检查冻结后收敛；2026-09-27 的 353 帧采样中，平滑后的平均速度变化率为原始值的 18.35%，峰值为 10.46%。这是写入速度的自动采样验证，不代表已人工确认最终草地和流体的视觉效果。

## 响应 DA 与 Notify

默认响应为 `/Game/Combat/Wind/DA_CharacterMotionResponse`。沿用 `AscendWindMotorProfile` 的形状、范围、边缘衰减和类型配置，使用新的 `MotionVelocityScale` 和 `MotionResponse` 控制速度倍率与空气跟随速度的响应率（1/s）。该路径不使用固定 `Strength`，也不会自动生成 Niagara 风效。

`Ascend Wind Output` NotifyState 只在窗口内覆盖响应 DA。当前轻击用 `DA_WindSaberSlash`，重击用 `DA_WindSaberHeavyBurst`；结束或取消后恢复默认响应。重叠窗口使用最后开始的有效 DA，各采样点仍只注入一次。Notify 不创建、销毁或复制采样源，停在窗口内也不会持续产生固定风。

Directional 使用实际运动 velocity 向量；Omni/Vortex 的大小来自实际运动速度，方向按所选径向/旋转模式分布。普通角色动作默认使用 Directional。倍率和范围越大，风响应越明显。

## 风场扩散与消费

每个采样点沿上帧到本帧的路径做连续覆盖，避免快速挥刀漏掉中间体素。局部空气速度按 `1-exp(-MotionResponse * Weight * dt)` 接近运动目标速度，随后进入现有对流和扩散模拟。动作停住只停止新注入，已经写入的空气仍继续模拟；扩散系数在场景 `AscendWindFieldActor.Field.Diffusivity` 配置。

底层复用风场的注册和 GPU 数据通道，每个点的组件在角色配置初始化时分配，角色结束时释放。共享 GPU 数据布局仍为 112 字节；motion 标识和响应率使用 `ShapeAndFalloff.ZW`，前一帧位置使用轴向量的 W 分量，静态场景 Motor 原有路径保持原语义。

Niagara 消费同一份 Volume：GPU 粒子系统暴露 `User.WindField`，并在 Particle Update 中执行风力模块。FluidNinja 也接收这些实际运动源。

FluidNinja 的 SmokeFire 路径将当前风输入合成到临时缓冲，供本步 Composite 和 Divergence 使用；不会写回持久 `RT_Painter`。这样角色画布的 Painter 双缓冲不会把挥刀速度留到后续帧反复注入。停止动作后，已有流体仍按 Ninja 自身的对流、压力及预设继续演化。SimplePainter 的绘制保留方式和 SideViewWater 水体力学路径保持原有行为。`GetWindInputRenderTarget()` 可查看最后一次合成输入；没有新风源时它不再被模拟读取。

## 配置与验证

构建后运行 `python Scripts/RunEditorPython.py Scripts/SetupCharacterWind.py`，迁移现有角色 DA 并保存技能响应窗口。重复执行保留已有采样点和自行调节的响应参数。

运行 `python Scripts/RunEditorPython.py Scripts/SetupAllCharacterWind.py` 配置全部角色。当前 16 个角色已启用，`BP_Dummy` 保持未配置；重复执行保留已有 DA 的调参。

- 主角保留 `DA_PlayerWindOutput`（7 点）；Saber、Archer、Fighter 分别使用 `DA_SaberWindOutput`、`DA_ArcherWindOutput`、`DA_FighterWindOutput`（各 7 点）。Saber 采样刀身，Archer 采样弓的两端，Fighter 增加双前臂。
- `BP_AscendEnemy` 使用 `DA_HumanoidWindOutput`（5 点）。
- ElementalDragon 和五种属性龙使用 `DA_DragonWindOutput`（13 点），覆盖躯干、头、双翼、尾巴和四肢；默认响应为 `DA_DragonMotionResponse`。
- 五种属性元素使使用 `DA_EmissaryWindOutput`（9 点），覆盖躯干、头、肩、前臂和双手；默认响应为 `DA_EmissaryMotionResponse`。

这些 DA 位于 `/Game/Combat/Wind/`。`VerifyAllCharacterWindAssets.py` 检查全部角色的绑定和骨骼名称；`VerifyAllCharacterWindPIE.py` 在临时角色上检查实际运动采样和源数量，并清理测试角色。当前全部 16 个角色均通过；结果分别写入 `Saved/AllCharacterWindAssets.json` 和 `Saved/AllCharacterWindPIE.json`。

`VerifyNinjaWindRetention.py` 检查默认和角色风预设的单/双缓冲：持续注入不累计 Painter 风速，停止后不重复读取旧风输入。测试保留 Painter、逐步清除求解器历史并填充测试流体密度，以隔离输入残留；没有测量场景中余流的实际消散时间。结果写入 `Saved/NinjaWindRetentionVerification.json`。

`VerifyCharacterWindNiagaraPIE.py` 验证无 Notify 的动作、半速/全速采样、冻结、瞬移和场景 GPU 粒子响应；`VerifyCharacterWindPIE.py` 验证技能 DA 覆盖、取消恢复，以及窗口过程中没有新增采样组件。验证只修改临时 PIE 世界，结束时恢复编辑器后台节流设置。结果写入 `Saved/CharacterMotionWindVerification.json`。自动化验证不替代实机手感确认。
