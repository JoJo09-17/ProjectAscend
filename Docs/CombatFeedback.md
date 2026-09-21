# 战斗反馈：镜头震动与手柄震动

命中反馈由 `UAscendCombatFeedbackComponent`（`Source/ProjectAscend/Combat/`）统一管理，镜头震动与手柄马达成对配置，不会出现"有震屏没震动"的脱节。组件由 `AAscendCharacterBase` 在 C++ 构造函数里创建，主角和敌人都有，不需要在蓝图里挂载。

## 触发点

| 事件 | 触发位置 | 方向参数 |
|---|---|---|
| 打中敌人（近战） | `UAscendMeleeCombatComponent::TraceBlade` 确认命中并造成伤害后 | 攻击者 → 命中点 |
| 打中敌人（近战终结段） | 同上，改用 `PlayFinisherHitLanded` | 攻击者 → 命中点 |
| 打中敌人（远程） | `AAscendRangedProjectile::ApplyDamageTo` 造成伤害后 | 射手 → 目标 |
| 自己受伤 | `UAscendAttributeSet::HandleIncomingDamageAttribute` 扣血后 | 攻击者 → 受害者 |
| 自己死亡 | `UAscendAttributeSet::HandleZeroHealthReached` | 无方向 |

受伤与死亡走属性集，因此任何伤害来源（近战、弹丸、后续新增的 GameplayEffect）都会自动带上反馈，不需要在每个技能里再写一遍。

## 连招终结段的专属震动

`LightAttacks` 的**最后一段**是终结段（当前四段连招即第四段）。它命中时改用 `Feedback|FinisherHitLanded` 脉冲：默认强度 0.85、时长 0.30 秒、四个马达通道全开，明显重于普通命中的 0.28 / 0.08 秒。

触发条件有三层，缺一不可：

1. **只走确认命中的分支**：脉冲在 `TraceBlade` 内、位于"目标敌对 + 伤害已应用"之后；挥空、砍墙、砍友军都不会触发，同一挥击内已记录的目标也不会重复触发。
2. **只在终结段**：`bCurrentAttackIsFinisher` 由 `StartAttack` 与 `TryAdvanceCombo` 按"当前段是否为 `LightAttacks` 最后一项"设置，重击恒为 false。
3. **一个伤害窗口只触发一次**：`bFinisherFeedbackPlayed` 在 `BeginDamageWindow` 复位；一次挥击命中多个敌人时，只有第一个吃终结脉冲，后续目标回落普通命中脉冲。

只要震动不要震屏：把 `FinisherHitLanded` 的 Shake 字段清零。想让别的段收尾（例如五段连招的第四段），调整 DA 里 `LightAttacks` 的顺序，或改成按段标记。

## 只对"看得见画面的人"播放

`GetImpulseController()` 只在控制器是本地控制器、或该控制器拥有 `PlayerCameraManager` 时返回，其余情况一律静默。这样监听服务器上远端玩家的角色不会震动本地画面。单机/PIE 下主角走本地控制器分支。

镜头震动还需要 `PlayerCameraManager`：没有相机的控制器（例如纯逻辑测试环境）会跳过震屏，但保留手柄震动。

## 可调参数

组件上三个 `FAscendFeedbackImpulse`（`Feedback|HitLanded`、`Feedback|DamageTaken`、`Feedback|Death`），每项包含：

- **镜头**：`ShakeDuration`、`ShakeLocationAmplitude`（cm，相机局部）、`ShakeRotationAmplitude`（度）、`ShakeFrequency`（Hz）、`ShakeFalloff`（衰减指数，越大越"前重后轻"）、`KickAmplitude`（沿冲击方向的推力，cm）、`KickRotation`（冲击带来的俯仰/偏航，度）。
- **手柄**：`RumbleIntensity`（0–1）、`RumbleDuration`，以及四个马达通道 `bRumbleLeftLarge` / `bRumbleLeftSmall` / `bRumbleRightLarge` / `bRumbleRightSmall`。小马达读作细颗粒，大马达读作重量。
- 组件级 `CameraShakeScale` / `RumbleScale` 可单独关掉其中一路（例如只留震屏不震手柄）。

默认值：命中轻短（0.14 秒、双小马达），受伤更重更长（0.3 秒、双大马达），死亡最强（0.55 秒、全通道）。

震屏用 `UAscendCameraShakePattern`：柏林噪声位移/旋转叠加一个沿冲击方向的"踢"，包络在结束时精确归零，相机不会从非零偏移突然回弹。`UAscendCombatCameraShake` 是 `bSingleInstance`——连续命中刷新同一个震动实例，不会把多个震动叠在一起。

各段连招可通过 `FAscendMeleeAttack::HitFeedbackScale` 单独缩放（DA 的 Feedback 分类），终结段通常配大于 1 更带感。

## 调试与验证

- 控制台 `ascend.Feedback.Debug 1` 打印每次脉冲的类型、时长、振幅、手柄强度与缩放（会标出 `FinisherHitLanded`）。
- 自动化测试 `Ascend.Combat.Feedback.Impulse` 覆盖：脉冲曲线方向与归零、单实例刷新、无控制器时静默、手柄句柄分配、震屏参数下发、"属性集结算伤害 → 受害者脉冲"的端到端链路，以及终结段门控（挥空不震、确认命中才震、同一窗口只震一次、新窗口重新武装、非终结段回落普通脉冲）。
- 手感参数仍需 PIE 实机确认；手柄震动需要真实手柄，键盘鼠标下不会有马达反馈。
