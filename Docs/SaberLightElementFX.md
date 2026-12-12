# Saber 元素特效配置

已接入 HellGirl 的轻击 1–4、第三轻击 B/C 两个追加小段、普通重击四段、轻击末段接飞刀四段，以及技能 1 四段。居合与 Power 原先没有这三类特效，已按伤害窗口加入空的元素效果入口，供后续制作。共覆盖 20 个 Montage。Manny 的对应 Montage 没有这套已制作的火特效，保持原样。伤害、击退、动作风和连招窗口仍由原战斗配置负责。

## 入口

内容浏览器目录：`/Game/Combat/FX/Saber/Light`。

为保留已有引用与调参，目录和总表继续使用最初的 Light 名称；现在也包含其他攻击和技能。

- `DA_SaberFX_Light_Set`：总表。`Elements` 指定每个元素的方案，`DefaultProfile` 是共用回退。`PreviewElement` 只影响动画编辑器预览，不修改角色在游戏中的元素。
- `DA_SaberFX_Fire`：现有火特效的完整配置。迁移保留 Niagara、挂点、偏移、缩放、尾迹时间、Canvas 局部空间标记、参数曲线、优先级和窗口结束保持设置。
- `DA_SaberFX_Default`：共用配置，初始为空，避免其他元素漏配时意外出现火焰。
- `DA_SaberFX_Water`：新增动作从对应火配置复制，武器拖尾改用 `/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_WaterTrail`；其他资源、偏移、缩放、尾迹时间和 Canvas 曲线暂与火一致。对象独立，后续调整水不会修改火。扩展时保留全部已有水配置和独立调参。
- `DA_SaberFX_Thunder / Wind / Earth`：事件名称已列好，初始继承空的共用配置，尚未制作对应元素效果。
- `LegacyBackup`：迁移前 20 个 Montage 的备份。运行时不引用这些备份。

总表将 `None` 与 `Fire` 都绑定火方案，保留当前无元素角色的试玩外观。需要无元素独立外观时，将 `None` 改为自己的方案即可。

## 调整一段效果

1. 打开该元素 DA，展开 `Cues`，找到 `Saber.Light01`、`Light02`、`Light03`、`Light04` 对应条目；第三下追加段使用 `Saber.Light03.B` 和 `.C`。
2. `Mode` 选择 `Replace`，然后编辑效果数组。`Inherit` 使用共用配置；`Disabled` 明确关闭该事件。`Replace` 的空数组也不会自动回退。
3. `Bursts` 为瞬发 Niagara，可改资源、角色/武器挂点、位置旋转缩放、最大寿命和 Ninja Canvas 绑定。普通 Niagara 可以关闭 `Bind Ninja Canvas`。
4. `WeaponTrails` 为武器持续特效，可添加多层 Niagara，分别配置挂点、偏移及停止后的消散时间。
5. `CanvasParameters` 为 Ninja 参数曲线，可以独立编辑曲线、混合方式、优先级，以及是否保持到 Montage 结束。

其他动作的条目前缀：

- `Saber.Heavy01` 至 `Saber.Heavy04`：普通重击。
- `Saber.LightFourthHeavy01` 至 `Saber.LightFourthHeavy04`：轻击末段接的飞刀连招。
- `Saber.Skill1.Stage01` 至 `Saber.Skill1.Stage04`：挑空、衔接、空中旋转、落地收招。
- `Saber.Skill2.Stage01.Effects`：居合的空窗口配置。
- `Saber.Ultimate.Stage01.Effects`：Power 的空窗口配置。

飞刀连招原先只有 Bursts 和 CanvasParameters，水方案暂沿用对应资源；提供的 WaterTrail 仅替换 WeaponTrails，未擅自替换飞刀瞬发 Niagara。空窗口配置可直接添加效果数组，并在 Montage 中调整窗口起止。

`Burst01` 等后缀标记原来的瞬发事件，Montage 使用 **Element FX Event**；此类事件只播放 Bursts。`Trail01 / Trail02 / Canvas01` 使用 **Element FX Window**，允许组合多个 Bursts、WeaponTrails 和 CanvasParameters。需要持续效果或新的时间窗口时，应使用 Window，而不是在瞬发 Event 中添加持续效果。

原先两个拖尾即使起止时间接近也保留各自标记，避免合并后损失精调时间。需要同一个时机多层效果时，可以在对应数组添加多个配置。不同元素共用事件时点；本轮没有新增每个元素独立的延迟时间轴、音效或贴花编辑器。

## 制作另一个元素

可以直接在预留 DA 中配置；也可以复制 `DA_SaberFX_Fire` 为自己的新 DA，逐项更换整套 Niagara、挂点和曲线，再在总表 `Elements` 中将该元素指向新 DA。无需复制或重做 Montage。

在总表切换 `PreviewElement` 后重新播放 Montage 预览，可检查对应元素的 Niagara 和武器拖尾。Ninja Canvas 参数曲线依赖角色实际 Canvas，完整流体表现需在 PIE 中验证。已开始的窗口持有当次解析结果，预览切换后从下一次事件开始使用新方案。

## 清理与验证

角色自己的组件管理每个 Montage 实例的效果，旧动作的 End 不会结束新动作。持续效果和 Canvas 参数曲线复用原有组件；瞬发效果保留最大寿命限制。Montage 覆盖、取消、受击、死亡时停止本次效果发射，已有粒子允许自然消散。

旋转循环再次进入同一个窗口时，先清理上一轮已结束但保持到 Montage 结束的曲线记录，避免每圈累积覆盖层。

瞬发 Event 使用普通通知队列，并从通知上下文取得准确的 Montage 实例 ID 后校验。持续 Window 使用分支通知；这样落地收招中同一时刻的 Burst 与 Canvas 不会争用一个分支通知时点。旧实例的延迟瞬发仍会被拒绝。

`MigrateRemainingSaberElementFX.py` 扩展剩余 14 个 Montage：迁移 41 个既有特效事件，新增居合、Power 两个空窗口；只补缺少的元素条目，不覆盖现有火、水调参。`VerifyRemainingSaberElementFX.py` 核对新增事件与备份的参数、时间和非特效通知。`VerifyRemainingSaberElementFXPIE.py` 在真实角色上分别用火、水播放这 14 个 Montage，检查路由解析及取消后的窗口清理；它直接播放动画，不代替输入手感验收。

`MigrateSaberLightElementFX.py` 只在首次转换时创建备份，并拒绝覆盖已有同名配方；再次运行已迁移的 Montage 不会重置调参。`TestSaberElementFX.py` 检查元素回退、禁用、迁移字段一致性、实例生命周期及原有特效/战斗回归。`VerifySaberLightElementFXPIE.py` 检查火元素提前连按、窗口输入、取消、水元素配置和无元素兼容路线。

`ConfigureSaberWaterLightFX.py` 按明确授权将水的轻击参数重新复制为当前火参数，再替换武器拖尾；它会覆盖水的轻击独立调参，不要把它作为日常校验脚本反复运行。该脚本保留其他动作的配置。

2026-09-29 验证：Development Editor 编译成功，24 个事件的迁移字段对照通过；7 项 C++ 自动化全部通过（ElementFX、WeaponNiagara、NinjaParameters 两项、MixedCombo、ContinuousSweep、FlyingBlade）。五条 PIE 路线全部通过：FireEarly / FireWindow / NoneCompatibility 各解析 24 次、FireCancel 解析 8 次后取消、WaterEmpty 解析零次，结束后均无残留事件窗口。记录为 `Saved/SaberLightElementFXPIE.json`。测试夹具在元素切换前停止旧 Montage 并等下一帧，遵守已有的“动作中禁止切换元素”规则。

验证期间修复了 FluidNinja 组件在已销毁测试世界之后清理延迟任务时的空世界访问，并重新完成测试与 PIE。原特效配置字段已严格比对；尚未做人工逐帧观感对比或实体手柄手感验收。

2026-09-29 扩展验证：Development Editor 编译成功；剩余 14 个 Montage 的资源对照通过，原有火、水条目保持不变；九项 C++ 回归全部通过（增加 SkillSlots、SpinSkill）。火、水各 14 个动作的 PIE 解析与取消清理全部通过。旋转循环分别解析 51、50 次事件，仍只保留四个活动记录，取消后清零。结果为 `Saved/RemainingSaberElementFXMigration.json`、`Saved/RemainingSaberElementFXVerification.json`、`Saved/RemainingSaberElementFXPIE.json`。迁移回归改为在备份的临时副本上验证，允许已迁移 DA 正常调参。

实际旋转技能 PIE 连按、停按与落地收招通过，悬停高度漂移为零，结束后伤害窗口关闭（`Saved/SaberSpinPIE.json`）。测试改为读取当前角色的技能 DA，并等待站稳后启动；落地检查使用实际 Walking 状态，因为当前地图中 Root Motion 前移约 82 cm 后落点比起点低约 7.2 cm，不再假设地图地面等高。未做人工视觉或实体手柄验收。
