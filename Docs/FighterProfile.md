# Fighter 主角职业（Fighter_Animations）

## 2026-11-02：当前角色的 3C 配置

当前 `BP_AscendFighter` 使用 `DA_Player_Fighter` 和 MuscularHornedGirl 目录下的 `DA_Fighter_MuscularHornedGirl`；下文 Manny 路径是原始资源记录，不能用旧初始化脚本覆盖当前角色。新调节入口为 `Scripts/SetupFighter3C.py`。

- 四段轻击沿用双手检测；四段重击按动画分别检测右脚、左脚、双脚、双脚。每段仍共享一次命中去重，双脚接触不会翻倍伤害。原伤害和播放倍率保留。
- 伤害 Notify 按当前重定向动画采样重新定位，连招衔接在伤害结束后开放。提前输入保留一条缓存，窗口内立即衔接，连续阶段保持同一个能力和移动锁。
- 每段通过 `DodgeCancelTime` 配置普通攻击的闪避取消时点，当前拳师轻重击均为 0。默认 -1 保留其他配置原有策略，职业技能仍遵守技能 DA 的取消规则。
- 每段通过 `MovementRecoveryTime` 配置移动收招。第四段重踢在落地后开放，避免空中直接切回跑步。移动不会抢走已缓存的下一段攻击。
- 近战追击从当前配置的 800 cm / 0.1 s 调为 300 cm / 0.16 s，停距 110 cm，并考虑双方胶囊半径。贴身不反向推开；取消、受击、死亡、切换角色时清理位移源和恢复计时器。
- 独立 `DA_Player3C_Fighter` 使用更紧的镜头跟随和较小的目标偏移；角色镜头臂长 1250 cm，起步加速度 3000、刹停减速度 2400。原闪避位移和 2.2 倍动画播放率保持同步。

动画检查记录在 `Saved/FighterMotion3CBefore.json`：41 段移动/闪避动画，每段 9 个组件空间采样，循环首尾无水平跳变，脚与 IK 目标匹配。本轮没有改动导入的骨骼轨迹。

验证入口：`Ascend.Combat.Fighter.CurrentRole3C` 覆盖当前模型的 16 种轻重混合连招、提前/窗口/快速输入、停止输入、移动收招、取消、技能接管、受击和死亡；`Scripts/VerifyFighter3CPIE.py` 在独立存档的图形 PIE 中检查真实角色、输入、踢击命中和镜头。脚本验证不等同于真人持手柄确认手感。

2026-09-21：首个技能使用 Combo_04，RT / R 触发，第三段连按 X 维持冲拳；独立 DA、逐拳伤害和镜头/手柄反馈见 [FighterRushSkill.md](FighterRushSkill.md)。普通轻重混合连招配置保留。

Fighter 是**第二个可玩职业**（拳套近战，无武器），与 Saber、Archer 共用同一套战斗与移动框架。角色蓝图是 `/Game/Blueprints/BP_AscendFighter`，档案是 `/Game/Combat/Melee/Profiles/DA_Fighter_Manny`，两者都从现有主角蓝图与档案派生，切换职业只需换角色蓝图。

## 资源与重定向

新购入的包在 `/Game/ArtAsset/Animations/Fighter_Animations`，自带一套 UE4 Mannequin（骨架资产是它自己的 `UE4_Mannequin_Skeleton`，和 Sword 包的 `SK_Mannequin` **不是同一个资产**），因此单独建了源 IK Rig 与重定向器：

- `/Game/Combat/Fighter/Rigs/IKR_FighterSource`：由项目 `IKR_Manny` 复制后换上包内骨架，并调用 `apply_auto_generated_retarget_definition()` **按新骨架重建链**（直接沿用项目 Manny 的链会在 `AutoAlignAllBones` 里断言崩溃）。
- `/Game/Combat/Fighter/Rigs/RTG_Fighter_Manny`：**全新创建**（复制来的重定向器带着旧骨架的姿势数据，同样会崩），源指向 IKR_FighterSource，目标仍是项目 `IKR_Manny`。
- 重定向后的序列在 `/Game/Combat/Fighter/Manny/Fighter_*`，Montage 在 `/Game/Combat/Fighter/Montages/`。

移动类素材按项目既有约定处理：关 Root Motion、锁定首帧根骨骼、`sync_foot_ik_tracks` 同步脚与 IK 目标；攻击类素材相反：`bake_pelvis_root_motion` 把骨盆位移转成 Root Motion 并开启。

## 连招

| 用途 | 来源 | Montage | 伤害 | 播放倍率 | 反馈缩放 |
|---|---|---|---|---|---|
| 轻击 1–4 | `20_Combo_05/combo_05-1..4` | `AM_Manny_Fighter_Light_01..04` | 12 / 14 / 18 / 22 | 1.0 | 1.0 |
| 重击 1–4 | `09_Combo_02/Combo_02-1..4` | `AM_Manny_Fighter_Heavy_01..04` | 18 / 22 / 26 / 34 | 0.9 | 1.2 |

两条链走的是 Saber 那套机制：提前缓存一次输入、前摇输入保留到窗口开启、衔接窗口取该段最后一个伤害窗口结束点、轻重链不互相串招、最后一段是终结段（命中时用手柄/镜头终结脉冲）。

**伤害窗口**：没有从动作数据反推（对 Saber 包的三次尝试都没能复现手工窗口），而是把 Saber 已验证窗口**按各段动画长度等比缩放**：例如轻击第 3 段 0.067–0.214 秒，占该段 17%；重击第 4 段 0.203–0.680 秒，占 31%。直接照抄绝对秒数会让 0.75 秒的短段套上 0.4 秒窗口、把衔接点拖到片子 76% 处。**需要在 PIE 中确认命中时机**，可直接拖 Montage 上的 `Ascend Melee Hit Window`。

## 移动与姿态

- `BS_Fighter_WalkRun`（战斗姿态）与 `BS_Fighter_RelaxedWalkRun`（普通姿态）：8 方向 + ±180 环绕共 9 个采样，速度参考 0/200/600，方向 −180…180；步频按包内对应 Root Motion 版本的实际移动速度校准。
- `ABP_Fighter_Manny`：由 `ABP_Manny` 复制后经 `configure_combat_locomotion` / `configure_combat_state_variants` 配置，父类为 `UAscendSaberAnimInstance`，槽位/同步组沿用 `Saber*` 命名（Fighter 走非 Archer 分支，动画蓝图与运行时代码两侧一致）。
- 两个姿态各 9 个方向的起步/停步，跳跃 Start/Loop/End，以及 Idle↔Combat 过渡。
- `bAlwaysCombatPose = true`：这个包没有 Walk↔Combat 的过渡片段，Fighter 常驻战斗姿态，避免切姿态时缺片段。

## 闪避（Montage 方案）

闪避位移仍由控制器施加的 Root Motion 力源负责，动画只提供姿势：按方向选一个 Montage 在 `MeleeSlot` 播放，混合 0.05 秒进、0.12 秒出。

- 8 个方向 + `Dodge_ToRun`：`AM_Manny_Fighter_Dodge_Back / Back_L_45 / L / Front_L_45 / Front / Front_R_45 / R / Back_R_45`（第 9 项重复 Back 以覆盖 ±180°）。
- 数组顺序与 `FAscendSaberMovementClips` 一致，`AAscendCharacterBase::ResolveDodgeClipIndex()` 按 45° 扇区取下标：0=后、2=左、4=前、6=右、8=后。**顺序写错会导致闪避动画错向**，自动化测试固定了这条契约。
- 调参：`DA_Fighter_Manny → Locomotion|Dodge`。

### 必须先把闪避片段转成原地动画

这个包的 Dodge 片段把位移写在 **root 骨骼**上，却**没有勾选 `Enable Root Motion`**，所以"关闭 Root Motion + 锁定 root"完全不生效：重定向后测得 pelvis 在组件空间里水平跑了 **300–605 cm**，模型会离开胶囊乱飞。处理顺序（与 AGENTS.md 的约定一致）：

1. `AscendMeleeEditorLibrary.make_locomotion_in_place(seq)` 先剥掉水平位移（保留步态与身躯摆动）；
2. 再 `sync_foot_ik_tracks(seq)` 把脚重新对齐 IK 目标；
3. 最后才设 `enable_root_motion=False` / `force_root_lock=True` / 首帧锁。

转换后 pelvis 水平位移降到 0–5.5 cm（`FixFighterDodgeInPlace.py` 会逐段量并断言）。走/跑、跳跃、受击片段已确认无需处理（分别为 1–2 cm、10 cm、3–4 cm）。

### 位移节奏与动画对齐

原动画的闪避步在 **0.52 秒**内走完约 **373 cm**（逐段量 root 轨迹，90% 位移时刻取平均），之后是约 0.8 秒收招。控制器的默认闪避是 1600 cm/s × 0.18 秒（288 cm），位移远早于动画结束；而单纯把位移拉长到动画长度（720 cm/s × 0.52 秒）又会让闪避变成"慢慢滑"，失去 Saber 那种一下弹出去的响应。

最终按 Saber 的节奏对齐：动画以 **2.2 倍速**播放，则原动画 0.52 秒的步对应实际 **0.24 秒**，位移用 **1560 cm/s × 0.24 秒 = 374 cm**（与 Saber 的 1600 cm/s 同量级），位移与动画的步同时结束，剩下约 0.37 秒是收招。

档案新增 `Dodge → Speed / Duration / PlayRate`，因此这些都在 DA 里调，Saber 不受影响（其 `Speed/Duration` 为 0，仍用控制器默认的 1600 / 0.18）。嫌动画太快就降 `PlayRate` 并同步放大 `Duration`。

## 近战吸附（冲刺近身）

Saber 的攻击朝向只在手柄锁定目标时生效，而锁定距离 `LockRange` 是 2000 cm——那是索敌距离，不能当攻击吸附用。Fighter 需要的吸附是**出手瞬间冲到敌人面前**，因此档案新增四个可配置字段，任何近战档案都能单独定自己的吸附：

| 字段 | 含义 | Fighter 取值 |
|---|---|---|
| `MeleeMagnetRange` | 触发吸附的最大距离（cm）；**0 = 关闭**，行为与改动前完全一致 | **300** |
| `MeleeMagnetHalfAngle` | 没有锁定目标时用于挑人的锥形半角（度） | **70** |
| `MeleeMagnetStopDistance` | 停在敌人前方多远（cm），应落在攻击可及范围内 | **110** |
| `MeleeMagnetDashDuration` | 冲刺持续时间（秒），越短越"弹" | **0.12** |

行为：

1. 在 `AAscendPlayerController::PrepareAttackFacing()` 里、**手动瞄准之后**执行，所以吸附优先于鼠标；
2. **先转向、后冲刺**：出手瞬间就转向目标（挥拳看起来是冲着敌人的），冲刺则**排到攻击真正起手之后**（`ApplyPendingMagnetDash()`）——因为起手会锁移动并重新打开蒙太奇 Root Motion，抢在起手前施加的位移会被吃掉；
3. 目标优先取**锁定目标**（锁定目标即使在身后也会冲过去），没有锁定时取锥内最近的敌人；
4. 落点在敌人前方、**攻击者原本接近的那一侧**（不会冲过头）；
5. **是位移不是瞬移**：控制器施加 `MeleeMagnet` 力源（`FRootMotionSource_ConstantForce`，优先级 600、高于闪避），所以中间有墙/敌人胶囊会把它挡下来，不会穿墙、也不会瞬移穿过敌人；
6. **速度随距离缩放**：力 = 位移 / `MeleeMagnetDashDuration`，即固定时长、按需加速，贴身短距离时也只是一小步，不会"贴着敌人还猛冲一下"；结束时速度被 `ClampVelocity` 收到 `MaxWalkSpeed`，不会带着冲刺速度滑出去；
7. 冲刺窗口内**让动画 Root Motion 让位**（临时 `IgnoreRootMotion`，`MeleeMagnetDashDuration` 后恢复 `RootMotionFromMontagesOnly`）。这不是可选优化：Fighter 的攻击蒙太奇自带 Root Motion，而 `UCharacterMovementComponent::PerformMovement` 在动画 Root Motion 生效时**会完全忽略所有 Root Motion Source**，实测冲刺只走了一帧多的距离（约 40 cm 而不是 150 cm）就没了。让位期间蒙太奇的姿势、Notify、伤害窗口照常，只是不再叠加它自己的前冲步；
8. 只有**一次攻击的第一段**冲刺；连招后续段只转向不位移，否则每段都冲一下会很跳。

停下的距离目标是 `MeleeMagnetStopDistance`，但如果两个胶囊在该距离已经接触，位移会提前停在接触点（约 70–90 cm），这是正确行为——测试因此断言"明显贴近且朝向正确"，而不是精确等于配置值。

测试同时钉住"冲过去比闪避更快"（`MeleeMagnetDashDuration < Dodge.Duration`），避免以后调闪避时长时把吸附调得比闪避还慢。

实现位置在控制器（客户端输入路径），与既有朝向逻辑一致；单机/PIE 有效。若要联机，需要改成服务器 RPC。

Saber 这四个字段保持 0 不启用；需要时在它的 DA 上填一组值即可。

## 调试可视化

`ascend.Combat.Debug 1` 打开战斗判定调试绘制（只对本地控制的近战角色生效，仅运行时绘制、不残留）：

| 图元 | 颜色 | 含义 |
|---|---|---|
| 跟随手部的盒子（有几个手就画几个） | 青（未激活）/ 红（伤害窗口激活） | 实际伤害判定盒，尺寸就是 `BladeLength × HitHalfWidth`，攻击范围大小直接看它 |
| 脚下圆环 | 青 | `BladeLength` 形成的攻击可及范围 |
| 大圆环 + 两条锥线 | 绿 | 吸附触发范围 `MeleeMagnetRange` 与锥形半角 `MeleeMagnetHalfAngle` |
| 到最近敌人的连线 + 敌人脚下圆环 | 黄 | 当前会被吸附的敌人，以及冲刺的落点距离 `MeleeMagnetStopDistance` |

`ascend.Combat.Debug 0` 关闭。另外两个更细的开关仍在：`ascend.Melee.Debug`（每次扫掠的命中线段）与 `ascend.Melee.ComboDebug`（连招缓存/衔接决策日志）。打开后每秒还会打一行心跳日志，方便确认模式真的生效：

```
[AscendCombatDebug] BP_AscendPlayerCharacter_C_0 has 2 box(es), lead at V(X=..., Y=..., Z=...) (blade 70 x 22, magnet 300, window closed)
```

> 想截图留证时，用系统截屏（对编辑器窗口截图）而不是引擎的 `HighResShot` / `AutomationLibrary.take_high_res_screenshot`：调试绘制属于逐帧的 debug draw 通道，高分辨率截图抓不到，会让人误以为功能没生效。

## 无武器判定（两只手都挂判定盒）

Fighter 不生成程序化刀剑与刀光：`CreateWeapon()` 只在 Saber 风格下建武器视觉，Fighter 的伤害盒直接挂在手骨上，因此扫掠命中判定与 Saber 共用同一套代码。

拳套没有刀身，最初照抄 Saber 的"拳套大小"（`BladeLength 34`、`HitHalfWidth 12`）判定明显偏小，实机反馈打不中。现在按"手臂长度 + 一个身位余量"放大到 **`BladeLength 70`**、**`HitHalfWidth 22`**（即 70 × 44 cm 的盒子），数值都在 DA 上，觉得还是小/太大直接改这两个字段，用 `ascend.Combat.Debug 1` 边打边看盒子即可。

组合拳两只手都会打人，所以判定盒**每只手各一个**：`WeaponBone = hand_r`（主手）+ 新增的 **`OffhandBone = hand_l`**（副手）。两个盒子用同一套尺寸、偏移与旋转，走的是同一条扫掠代码（`GetDamageBoxTransforms()` 列出这一帧的全部盒子，`TraceDamageBoxes()` 逐个扫掠），所以左勾拳和右直拳一样能命中；`OffhandBone` 留空（`None`）就是单手职业，Saber 保持留空，伤害仍由刀身视觉决定。

## 脚本

| 脚本 | 用途 |
|---|---|
| `SetupFighterLocomotion.py` | 建重定向器、重定向移动素材、建两个混合空间、配置 ABP、创建 DA 并写入风格与动画类 |
| `SetupFighterStates.py` | 重定向起停/跳跃/过渡/闪避/受击，生成闪避与受击 Montage，配置姿态变体图 |
| `SetupFighterCombos.py` | 重定向 Combo_05 / Combo_02、生成 8 个攻击 Montage 并写伤害窗口、写入 DA、复制出 `BP_AscendFighter` |
| `FixFighterDodgeInPlace.py` | 把闪避片段转原地并重同步脚部 IK，逐段量测并断言水平位移低于 25 cm |
| `SetFighterDodgePacing.py` | 从源片段 root 轨迹推出有效步时长与距离，写入 `Dodge.Speed/Duration` |
| `TuneFighterProfile.py` | 写入近战吸附范围/半角/停距/冲刺时长、判定盒尺寸与副手骨、闪避速率、时长、速度（最终调参入口） |
| `InspectFighterPelvisTravel.py` | 量测各类片段的 pelvis 水平位移，用于发现"锁 root 但位移还在"的问题 |
| `VerifyFighterProfile.py` | 只读校验：风格、连招段数、槽位、伤害窗口、闪避顺序与原地性、位移覆盖、受击、状态片段、角色蓝图指向 |
| `SurveyFighterPack.py` / `ListFighterAssetNames.py` / `CompareFighterSkeleton.py` | 素材与骨架摸底 |

生成脚本会重设伤害窗口，手工调好后不要重跑 `SetupFighterCombos.py`。

## 验证

- Editor 模块编译通过；`Ascend.Combat` 六项回归通过，其中 `Ascend.Combat.Fighter.Profile` 覆盖：风格属于近战、ABP 已指定、Combo_05 四段与 Combo_02 四段、每段有 Montage 与伤害、闪避 9 项与 ToRun、Idle↔Combat 过渡、常驻战斗姿态、闪避方向下标契约（前 4 / 右 6 / 左 2 / 后 8 / 前左 3 / 后右 7）、Fighter 风格能起手轻击与重击（走共用近战组件）、手部判定盒参数（`hand_r` + `hand_l` 各一个 70 × 44 cm 盒子，放个敌人上去能被该盒子扫到，武器职业仍是单手），以及吸附冲刺：起手前只转向并记录目标（不产生位移）、起手后生成 `MeleeMagnet` 力源（**不是瞬移**）、时长为 `MeleeMagnetDashDuration`、力方向指向目标、`速度 × 时长 ≈ 间距 − 停距`、比闪避更快、超出范围既转向也不锁定目标。
- PIE 实测见下面的变更记录（260 → 88.6 cm 并命中）；调试可视化用系统截屏确认，效果图为 `Saved/Screenshots/WindowsEditor/EditorWindow.png`。**2026-09-19 用户实机复测确认手感通过**（吸附冲刺节奏、判定盒大小与双手命中、调试可视化三项定稿，详见下面的"PIE 确认状态"）。
- 资源报告：`Saved/FighterLocomotionSetup.json`、`Saved/FighterStatesSetup.json`、`Saved/FighterCombosSetup.json`、`Saved/FighterProfileTuning.json`、`Saved/FighterProfileVerification.json`；测试日志 `Saved/Logs/FighterProfileTests.log`。

> 回归命令要**带渲染**跑（`-windowed -ResX=320 -ResY=240`）而不是 `-nullrhi`：`AAscendEnemyCharacter` 的命中特效走 Niagara，而没有渲染器时 Niagara 的预剔除会把每次生成都丢掉，`Ascend.Combat.Enemy.HitReaction` 里"延迟爆发拿到投射物方向"这一条就永远无法成立（测试在这种情况下会给出 warning 并跳过该断言，不再误报失败）。
> 编译约定：编辑器开着时构建会把 DLL 写成 `UnrealEditor-ProjectAscend-000N.dll`（模块加载器只认无后缀的那个），所以必须先用 `Scripts/SaveAndCloseEditor.py` 关闭编辑器再编译。若发现 `Binaries/Win64` 里出现带后缀的 DLL，说明那几次编译没进到实际加载的模块，清掉后缀文件重编一次。
> 同一项目被开了两个编辑器时，`Scripts/RunEditorPython.py` 会因为"期望恰好一个编辑器"直接失败；用 `Scripts/ProbeEditorNodes.py` 看有几个实例，用 `Scripts/CloseEditorInstance.py --pid <pid>` 单独保存并关闭多余的那个（第二个实例在启动加载期间会锁住资产文件，导致第一个实例保存失败）。

## 尚未接入（包内已有素材）

格挡姿态（Block_RM/IP）、空中连招、翻滚、处决、空中攻击、蓄力攻击、转身动画、重受击/倒地/死亡。需要时按同样流程再补一轮重定向与配置。

## PIE 确认状态

**已由用户实机确认（2026-09-19，结论：手感很好，确认通过）**：

1. **吸附冲刺的手感**：0.12 秒冲过去是"弹一下"的节奏，贴脸时没有多余冲刺感，冲进敌人堆也没被胶囊卡住 → `MeleeMagnetDashDuration 0.12` / `MeleeMagnetStopDistance 110` 定稿；
2. **判定盒 70 × 44 cm**：配合吸附停距，贴到面前能稳定扫到敌人，左右手都能命中 → `BladeLength 70` / `HitHalfWidth 22` / `WeaponBone hand_r` + `OffhandBone hand_l` 定稿；
3. **调试可视化**：`ascend.Combat.Debug 1` 的判定盒、可及圈、吸附范围与锥线、最近敌人连线/落点圈都符合预期，保留为默认关闭的调试开关。

**仍待确认（本轮未单独验证）**：

1. 轻击/重击的命中时机（窗口是等比缩放的，重点看第 2、4 段）；
2. 攻击位移与移动锁在连招中的连续性；
3. 八个方向的闪避动画是否与输入方向一致（尤其前后 45°），以及位移距离 374 cm 是否合适（嫌短/嫌长改 `Dodge.Speed`，嫌收招长改 `Dodge.PlayRate`）；
4. 起步/停步与常驻战斗姿态的过渡、脚部是否打滑（步频已按 RM 校准，仍可能需微调）。

## 变更记录

2026-09-19（七）：用户实机复测通过，本轮 3C 改动定稿。
- 吸附冲刺节奏（0.12 s / 停距 110 cm）、判定盒 70 × 44 cm 且左右手都能命中、`ascend.Combat.Debug` 可视化三项均确认手感良好，参数不再调整。文档的"PIE 确认状态"已把这三项从待确认移到已确认。

2026-09-19（六）：判定盒补到左手。
- 组合拳两只手都出手，判定盒也改成**每只手一个**：档案新增 `OffhandBone`，Fighter 设为 `hand_l`（主手仍是 `hand_r`）。两个盒子同尺寸同偏移，走同一条扫掠路径（`GetDamageBoxTransforms()` / `TraceDamageBoxes()`），调参脚本与校验脚本都会检查这只手有没有配。
- Saber 等武器职业 `OffhandBone` 留空，仍是单判定盒（刀身视觉决定）；`ascend.Combat.Debug` 现在会把每个判定盒都画出来，心跳日志也会报盒子数量。
- 测试新增：副手骨为 `hand_l`、每只手一个盒子、两个盒子位置不同且都在身体外侧、把一个敌人放在任意一个盒子上都能被该盒子扫到、武器职业保持单手。`Ascend.Combat` 六项回归通过；PIE 截图（`Saved/Screenshots/WindowsEditor/TwoHandBoxes.png`）可见左右手各一个青色判定盒。

2026-09-18（五）：实机验证吸附冲刺并修掉 Root Motion 冲突。
- **PIE 实测**：把角色放到 `BP_Archer_C_2` 前方 260 cm 处挥轻击，日志 `[AscendMagnet] target=BP_Archer_C_2 gap=260 travel=150 speed=1250 duration=0.120 stop=110`，落点距离 260.1 → **88.6 cm**（胶囊接触），日志同时出现 `[AscendMelee] ... hit BP_Archer_C_2; health=178.0`，即冲刺后这一拳真的打中了——判定盒放大到 70 × 44 cm 后，贴到面前就能扫到。
- 修掉一个只有实机才暴露的问题：攻击蒙太奇自带 Root Motion 时 CMC 会忽略 Root Motion Source，冲刺只剩一帧多（约 40 cm）就失效；现在冲刺排在起手之后并让动画 Root Motion 让位一个冲刺窗口。
- `ascend.Combat.Debug` 在 PIE 中截图确认：绿色吸附圈 + 锥线、黄色最近敌人连线与停距圈、手部青色/红色判定盒都正常显示。

2026-09-18（四）：吸附改成冲刺、判定盒放大、新增调试可视化。
- 吸附不再瞬移：改为控制器施加 `MeleeMagnet` 力源（固定 `MeleeMagnetDashDuration`、速度按间距缩放、结束时限速），因此是**位移**而非瞬移，会被墙和敌人胶囊挡下；档案新增 `MeleeMagnetDashDuration`（Fighter 0.12 秒）。测试新增"力源存在 / 时长等于配置 / 力方向指向目标 / 速度×时长≈间距−停距 / 比闪避更快 / 超范围不响应"。
- 拳套判定盒按实机反馈放大：`BladeLength 34 → 70`、`HitHalfWidth 12 → 22`。
- 新增 `ascend.Combat.Debug`：绘制伤害判定盒（青/红）、攻击可及范围、吸附范围与锥形半角、最近敌人与冲刺落点。
- 工程侧：清理了带 `-000N` 后缀的陈旧 DLL（编辑器开着时编译的产物不会被加载），关闭编辑器后重新链接规范 DLL 并跑回归；发现 `Ascend.Combat.Enemy.HitReaction` 的延迟爆发断言依赖渲染器（无渲染器时 Niagara 预剔除导致特效根本不生成），现在无渲染器运行会给出 warning 并跳过该条，回归改为带渲染执行，六项全绿。

2026-09-18（三）：吸附改成瞬移近身。
- 之前的实现只是"转向最近敌人"，不是要的效果。现在 `MeleeMagnetRange` 内的目标会被**瞬移到其面前**（`MeleeMagnetStopDistance` 处、接近侧、扫掠防穿墙）并转向它；锁定目标优先、否则取锥内最近敌人；只有第一段位移，连招后续段只转向。
- Fighter 取值：300 cm / 70° / 110 cm；Saber 保持 0 不启用。
- 测试改为断言"明显贴近目标 + 朝向正确 + 确实发生了位移 + 超范围不位移"，`Ascend.Combat` 六项回归通过。

2026-09-18（二）：新增 `MeleeMagnetRange` / `MeleeMagnetHalfAngle`（转向版吸附）与闪避 Saber 节奏（2.2 倍速动画、1560 cm/s × 0.24 秒 = 374 cm）。

2026-09-18（一）：闪避"乱跑"修复。重定向后的闪避片段沿 root 骨骼水平跑了 300–605 cm（包内片段把位移写在 root 上但没勾 Enable Root Motion），转原地 + 重同步脚部 IK 后降到 0–5.5 cm。
