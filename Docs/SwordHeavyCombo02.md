# Saber 重击连招（第二套动作）

`DA_Saber_Manny` 的 `HeavyAttacks` 使用购买资源里的第二套连招：`/Game/ArtAsset/Animations/Sword_Animations/Animations/Sequence2/02_Attack/02_Combo_Attack_02` 的四段（Manny 版本），经 `RTG_Sword_Manny` 重定向到项目 Manny 骨架。

- 重定向序列：`/Game/Combat/Melee/Manny/SwordAttack02/Manny_Saber_Combo_Attack_02_01..04_Seq`
- Montage：`/Game/Combat/Melee/Montages/AM_Manny_Saber_Heavy_02_01..04`（MeleeSlot，混合 0.1 秒）

## 逻辑与轻攻击一致

重击从"单段动画"改成**连招链**，走的是轻攻击同一套机制：`TryAdvanceCombo` 提前缓存一次输入、衔接窗口取该段最后一个伤害窗口结束点（`ComboTransitionTime = -1` 自动）、前摇输入保留到窗口开启、覆盖时保持能力与移动锁、`HitFeedbackScale` 逐段可调。差异只有两点：

- **输入不跨链**：轻击链只缓存轻击、重击链只缓存重击，按错键不会串招。
- **换链重置**：从轻击链切到重击链（或反之）从该链第一段重新起手，不会接着另一条链的进度。

重击链仍然**不能被闪避取消**（`IsHeavyAttacking` 拒绝），这是原有的取舍；轻击链照旧可被闪避打断。

`HeavyAttack`（旧的单段 `AM_Manny_Sword_Heavy`，伤害 36、倍率 1.15）保留为**兜底**：`HeavyAttacks` 为空时才会使用，因此删掉新链不会让重击失效。

## 伤害与反馈

| 段 | Montage | 伤害 | 播放倍率 | 反馈缩放 |
|---|---|---|---|---|
| 1 | AM_Manny_Saber_Heavy_02_01 | 20 | 0.85 | 1.2 |
| 2 | AM_Manny_Saber_Heavy_02_02 | 24 | 0.85 | 1.2 |
| 3 | AM_Manny_Saber_Heavy_02_03 | 28 | 0.85 | 1.2 |
| 4（终结段） | AM_Manny_Saber_Heavy_02_04 | 36 | 0.85 | 1.2 |

播放倍率 **0.85**（旧单段重击是 1.15）让重击读起来是一次"投入"的挥击。伤害窗口写在 Montage 时间轴上，因此按倍率自动缩放：例如第 1 段窗口 0.10–0.37（Montage 时间）对应实际 0.118–0.435 秒。缓冲与衔接逻辑按真实时间工作，前摇输入会在本段窗口开启前一直保留，所以减速不会丢输入。

重击键位见 [CombatInput.md](CombatInput.md)（手柄 Y，2026-09-18 从右扳机改过来）。

第四段是这条链的终结段，命中时使用镜头/手柄的 `FinisherHitLanded` 脉冲（见 [CombatFeedback.md](CombatFeedback.md)），门控同样是"确认命中且一个伤害窗口只触发一次"。

## 伤害窗口如何定的

窗口时序**沿用第一套轻击连招已发布的窗口**（0.10/0.27、0.13/0.48、0.10/0.22、0.17/0.40），因为两套资源来自同一个包、同一角色与武器，动画长度也接近（1.67–1.93 秒 vs 1.58–1.87 秒），这样两条链的节奏与手感一致。

没有从动作数据反推窗口，原因写在脚本注释里：`AnalyzeComboWindowTiming.py`、`PlanComboWindowTiming.py`、`AnchorComboWindowTiming.py` 三次尝试都无法复现第一套的窗口（第一套存在两段快速挥击，手工窗口对准第一段，而速度峰值出现在第二段；按峰值"校准"得到的前后留白在不同段之间从 0.037 到 0.161 不等，说明原窗口是手工摆的，不是从运动数据推的）。硬套自动推送的时序反而可能让判定错过实际接触帧。

`MeasureComboWindowMetric.py` 用"窗口内平均刀尖速度 / 该段峰值"做体检：第一套已发布配置为 0.376 / 0.353 / 0.326 / 0.201，第二套沿用窗口后为 0.289 / 0.193 / 0.252 / 0.158 —— 同一量级，第 2、4 段偏软（与第一套第 4 段相当），**建议在 PIE 中重点看这两段的命中时机**，需要时直接拖动 Montage 上的 `Ascend Melee Hit Window` 区间。

## 脚本

| 脚本 | 用途 |
|---|---|
| `SetupSwordHeavyCombo02.py` | 重定向四段、烘焙骨盆 Root Motion、建 Montage、写伤害窗口与 Slot |
| `ConfigureSwordHeavyCombo02.py` | 把四段写进 `DA_Saber_Manny.HeavyAttacks`（伤害/倍率/反馈缩放/播放倍率）并回读校验 |
| `MeasureComboWindowMetric.py` | 刀尖速度体检：对比两条链的窗口质量 |
| `Analyze/Plan/AnchorComboWindowTiming.py` | 自动推导窗口的尝试与数据（结论：不采用） |

生成脚本会重设 Notify 窗口，手工调好时点后不要重跑 `SetupSwordHeavyCombo02.py`；只改伤害/倍率请用 `ConfigureSwordHeavyCombo02.py`。

## 验证

- Editor 模块编译通过，`Ascend.Combat` 五项回归通过；`Ascend.Combat.Melee.ContinuousSweep` 覆盖：DA 里四段重击链、重击起手、提前按键缓存、窗口开启后进入第二段、同一能力与移动锁保持、轻击键不串入重击链、闪避仍拒绝取消重击链、最后一段标记为终结段、换链从第一段重新起手。
- 日志：`Saved/Logs/HeavyComboTests.log`，配置报告：`Saved/SwordHeavyCombo02Setup.json`、`Saved/SwordHeavyCombo02Profile.json`。
- 实机手感（尤其第 2、4 段的命中时机与重击的移动锁/位移）仍需 PIE 确认。
