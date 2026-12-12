# Saber 重击连招（第二套动作）

`DA_Saber_Manny` 的 `HeavyAttacks` 使用购买资源里的第二套连招：`/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack/02_Combo_Attack_02` 的四段（Manny 版本），经 `RTG_Sword_Manny` 重定向到项目 Manny 骨架。

- 重定向序列：`/Game/Combat/Melee/Manny/SwordAttack02/Manny_Saber_Combo_Attack_02_01..04_Seq`
- Montage：`/Game/Combat/Melee/Montages/AM_Manny_Saber_Heavy_02_01..04`（MeleeSlot，混合 0.1 秒）

## 逻辑与轻攻击一致

Saber 的轻重击共用四段进度，走同一套机制：`TryAdvanceCombo` 提前缓存一次输入、衔接窗口取该段最后一个伤害窗口结束点（`ComboTransitionTime = -1` 自动）、前摇输入保留到窗口开启、覆盖时保持能力与移动锁、`HitFeedbackScale` 逐段可调。

- **按段切换**：X → Y → X → Y 播放轻 1 → 重 2 → 轻 3 → 重 4。第四段结束后的下一次输入回到第一段。
- **最新输入覆盖**：窗口开启前只保留下一段的一次输入，后按的 X／Y 更新这一段的类型；不会因快速连按直接跳过当前打击。窗口已开启时按键立即衔接，保留 Montage 的姿态混合。
- **重置**：自然收招后的 `MeleeComboResetDelay` 内仍能按共享段数续接；超时、闪避、受击、死亡或外部技能打断后从第一段开始。停止输入不会自动续招。

闪避规则由**当前正在播放的段落**决定：重击仍不能被闪避取消，轻击可被打断。缓存下一段 Y 不会影响当前轻击的取消能力；缓存 X 也不会提前解除当前重击限制。每次切换使用被选中段落自己的伤害、攻速、Notify 与反馈；选到重击第四段时保留身后闪身。

开关在 `DA_Saber_Manny → Combo → AllowMixedCombos`，已开启。Fighter 等其他 DA 默认保留分离连招。`ConfigureSaberMixedCombos.py` 只开启此开关并检查所有轻重击配置未改变。第四段闪身所屏蔽的 Root Motion 在下一段混入时恢复，不需要先解除攻击移动锁。

`HeavyAttack`（旧的单段 `AM_Manny_Sword_Heavy`，伤害 36、倍率 1.15）保留为**兜底**：`HeavyAttacks` 为空时才会使用，因此删掉新链不会让重击失效。

## 伤害与反馈

| 段 | Montage | 伤害 | 播放倍率 | 反馈缩放 |
|---|---|---|---|---|
| 1 | AM_Manny_Saber_Heavy_02_01 | 20 | 1.0 | 1.2 |
| 2 | AM_Manny_Saber_Heavy_02_02 | 24 | 1.15 | 1.2 |
| 3 | AM_Manny_Saber_Heavy_02_03 | 28 | 1.5 | 1.2 |
| 4（终结段） | AM_Manny_Saber_Heavy_02_04 | 36 | 1.5 | 1.2 |

2026-09-21 混合连招接入时，DA 中重击逐段倍率为 **1.0 / 1.15 / 1.5 / 1.5**；本次完整保留用户调参。伤害窗口写在 Montage 时间轴上，实际时间随逐段倍率与角色攻速同步缩放；衔接窗口取该段最后一个伤害窗口结束点。前摇输入保留至窗口开启，窗口已开启时直接混入下一段。

四段动画长度 1.717 / 1.783 / 1.667 / 1.933 秒（Montage 时间）。连续输入会在各段的衔接窗口切换，无需等待整段收招；停止输入时当前动作正常结束。后续手感调整以 DA 的逐段 `PlayRate`、`ComboTransitionTime` 和 Montage 伤害窗口为准。

重击键位见 [CombatInput.md](CombatInput.md)（手柄 Y，2026-09-18 从右扳机改过来）。

第四段是这条链的终结段，命中时使用镜头/手柄的 `FinisherHitLanded` 脉冲（见 [CombatFeedback.md](CombatFeedback.md)），门控同样是"确认命中且一个伤害窗口只触发一次"。

第四段还会在 Montage 0.12 秒的 `Ascend Blink Behind Locked Target` Notify 闪到当前明确锁定敌人的身后，并重新面向敌人。距离与限制在 `DA_Saber_Manny → HeavyAttacks[3] → Reposition` 调整：`BlinkBehindDistance` 默认 110 cm，`BlinkMaxTargetRange` 默认 1200 cm。目标无效、死亡、超距、视线被场景遮挡或身后胶囊空间不安全时跳过位移；不会自动猜测另一个目标。闪身成功后忽略该段剩余的动画 Root Motion，防止角色落点继续漂移，攻击结束会恢复正常 Root Motion 模式。

## 伤害窗口如何定的

窗口时序**沿用第一套轻击连招已发布的窗口**（0.10/0.27、0.13/0.48、0.10/0.22、0.17/0.40），因为两套资源来自同一个包、同一角色与武器，动画长度也接近（1.67–1.93 秒 vs 1.58–1.87 秒），这样两条链的节奏与手感一致。

没有从动作数据反推窗口，原因写在脚本注释里：`AnalyzeComboWindowTiming.py`、`PlanComboWindowTiming.py`、`AnchorComboWindowTiming.py` 三次尝试都无法复现第一套的窗口（第一套存在两段快速挥击，手工窗口对准第一段，而速度峰值出现在第二段；按峰值"校准"得到的前后留白在不同段之间从 0.037 到 0.161 不等，说明原窗口是手工摆的，不是从运动数据推的）。硬套自动推送的时序反而可能让判定错过实际接触帧。

`MeasureComboWindowMetric.py` 用"窗口内平均刀尖速度 / 该段峰值"做体检：第一套已发布配置为 0.376 / 0.353 / 0.326 / 0.201，第二套沿用窗口后为 0.289 / 0.193 / 0.252 / 0.158 —— 同一量级，第 2、4 段偏软（与第一套第 4 段相当），**建议在 PIE 中重点看这两段的命中时机**，需要时直接拖动 Montage 上的 `Ascend Melee Hit Window` 区间。

## 脚本

| 脚本 | 用途 |
|---|---|
| `SetupSwordHeavyCombo02.py` | 重定向四段、烘焙骨盆 Root Motion、建 Montage、写伤害窗口与 Slot |
| `ConfigureSwordHeavyCombo02.py` | 把四段写进 `DA_Saber_Manny.HeavyAttacks`（伤害/倍率/反馈缩放/播放倍率）并回读校验 |
| `TuneSaberHeavyPace.py` | **只改播放倍率**的调参脚本（重建数组写回，不碰伤害/窗口），改手感时用它 |
| `ConfigureSaberHeavyBlink.py` | 只配置第四段锁定目标身后闪身、距离和 Notify 时点，保留现有伤害与攻速 |
| `DumpSaberHeavy.py` | 只读打印重击链当前数值，确认改没改上 |
| `MeasureComboWindowMetric.py` | 刀尖速度体检：对比两条链的窗口质量 |
| `Analyze/Plan/AnchorComboWindowTiming.py` | 自动推导窗口的尝试与数据（结论：不采用） |

生成脚本会重设 Notify 窗口，手工调好时点后不要重跑 `SetupSwordHeavyCombo02.py`；只改伤害/倍率请用 `ConfigureSwordHeavyCombo02.py`，只改手感（播放倍率）用 `TuneSaberHeavyPace.py`。

> 踩坑：`get_editor_property()` 取出的结构体是**拷贝**，就地 `set_editor_property` 会被静默丢弃（脚本看起来"跑成功了"但数据没变）。改 `HeavyAttacks` 这类结构体数组必须新建 `unreal.AscendMeleeAttack()` 重新组装后整体写回，并读回断言；另外 `play_rate` 是 float32，比较要用容差而不是 `==`。

## 验证

- 重击最初接入时，Editor 模块与五项回归通过；当时测试的是轻重链分离策略。现在 Saber 改为共享段数，`Ascend.Combat.Saber.MixedCombo` 覆盖 16 种四键组合、最新输入覆盖、当前段取消规则、Root Motion 恢复与中断清理，旧分离策略仍可通过 DA 关闭混合后使用。
- 日志：`Saved/Logs/HeavyComboTests.log`，配置报告：`Saved/SwordHeavyCombo02Setup.json`、`Saved/SwordHeavyCombo02Profile.json`；播放倍率调参报告：`Saved/SaberHeavyPace.json`。
- 实机手感（尤其第 2、4 段的命中时机与重击的移动锁/位移）仍需 PIE 确认。

2026-09-21 混合连招验证：Editor 编译、玩家/敌人 16 种四键组合及核心近战回归通过。混合测试还覆盖提前输入不丢失、开放窗口即时切换、当前伤害窗口阻止跳段、过期/中断重置、自然收招续段、重击第四段后 Root Motion 恢复、敌人实际受击与死亡清理。日志为 `Saved/Logs/SaberMixedComboVerifiedNull.log` 和 `Saved/Logs/SaberMixedCombatTests.log`。相关七项回归通过，已有 `Enemy.HitReaction` 材质基线断言仍失败，与此前相同；本次没有修改其材质实现。X/Y 交替的视觉混合和手感仍需 PIE 实机确认。

## 变更记录

2026-09-21：**重击播放倍率 0.85 → 1.15（调回正常节奏）**。
- 实机反馈"重击太慢"，而 DA 里当时其实已经是 1.0（动画原速），文档与生成脚本里仍写着 0.85 —— 两处口径不一致。现在统一为 **1.15**（旧单段重击的倍率），文档表格、`ConfigureSwordHeavyCombo02.py` 的常量与 DA 三者一致。
- 新增 `TuneSaberHeavyPace.py`（只改 `play_rate`，重建数组写回 + 读回断言）与只读的 `DumpSaberHeavy.py`；报告见 `Saved/SaberHeavyPace.json`。
- 伤害（20/24/28/36）、反馈缩放（1.2）、伤害窗口与 Montage 资产都没有改动。
