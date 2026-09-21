# 元素能量（击杀掉落 + 按住 RT 吸收）

2026-09-20：击杀掉落改为一个 `AAscendEnergyOrb` Actor。DA 的 `OrbsPerKill` 在 Niagara 激活前写入 `User.spawncount`（兼容整数或浮点参数），粒子的分布由 Niagara 管理；当前效果为 `/Game/ArtAsset/VFX/Niagara/NS_EnergyOrb`。Actor 携带 `OrbsPerKill × EnergyPerOrb` 的总能量，整组一起吸收并只结算一次；`OrbsPerKill <= 0` 不生成 Actor。`DropEnergy()` 返回值和 `OnEnergyDropped` 的数量仍表示逻辑球数，吸收计数表示已吸收的 Actor 数量。

玩法循环：**击杀敌人 → 掉落元素能量球 → 按住 RT 吸取范围内的球 → HUD 上的蓝色能量槽（`Mana` 属性）增长 → 消耗能量放技能**（例如 `GE_LeapSlam_Cost` 的 LeapSlam，基础 20 点）。

能量槽直接复用引擎里那条蓝条：`UAscendAbilitySystemWidget` 早就把 `Mana / MaxMana` 桥接给 `WBP_MainHUD`，所以 UI 一行没改，只是把初始值改成 0 —— 不吸收就没有能量可用。

## 属性与初始值

| 项 | 值 | 位置 |
|---|---|---|
| `Mana`（蓝条当前值） | **0** | `UAscendAttributeSet` 构造函数 + `AbilitySet_Player` 的属性初始化器 |
| `MaxMana`（蓝条上限） | 100 | 同上 |
| 挥空/满槽行为 | `Mana` 在 `PreAttributeChange` 里被夹到 `[0, MaxMana]`，吸满后不会再涨 | `AscendAttributeSet.cpp` |

**两条初始化路径都要为 0**：C++ 里 `InitMana(0.f)` 只是 CDO 默认值，运行时玩家角色的属性由 `AAscendCharacterBase::InitializeGAS()` 应用 `AbilitySet_Player` 的 `GrantedAttributeInitializers` 决定——那里如果还写着 100，进游戏就是满槽（这是实机才发现的问题，见文末踩坑记录）。

## 资产

| 资产 | 用途 |
|---|---|
| `/Game/Combat/Energy/DA_EnergyDrop`（`UAscendEnergyProfile`） | 掉落与吸收的统一配置入口 |
| `/Game/Combat/Energy/M_EnergyOrb` | 自发光球体材质（**备用外观**）：Unlit + Emissive = `Color` × `Glow` |
| `/Game/Combat/Energy/M_EnergyOrbSprite` | Niagara 精灵材质：在 `M_EnergyOrb` 基础上改成 Additive，并加了径向衰减 |
| `/Game/Combat/Energy/NS_EnergyOrb` | 能量球 Niagara 系统：`OrbCore`（常驻柔光核心）+ `OrbMotes`（迸发小颗粒） |

DA 上的参数：

| 字段 | 含义 | 默认 |
|---|---|---|
| `OrbsPerKill` | 写入 Niagara `User.spawncount`；每次击杀只生成一个承载 Actor，0 禁用掉落 | 1 |
| `EnergyPerOrb` | 单个球携带的能量（吸收后加进 `Mana`） | 10 |
| `DropScatterRadius` | 旧版 Actor 散布参数，当前不使用；粒子分布在 Niagara 中配置 | 70 cm |
| `OrbLifetime` | 未被吸收时多久消失；0 = 一直留着 | 0 |
| `OrbRadius` / `OrbColor` / `OrbMaterial` | 球的尺寸、自发光颜色、材质覆盖 | 18 cm / 青蓝 / `M_EnergyOrbSprite` |
| `OrbNiagaraSystem` | 球的 Niagara 效果；**留空则退回自发光球体** | `NS_EnergyOrb` |
| `OrbGlow` | 材质的自发光倍率（`Glow` 参数） | 6 |
| `AbsorbEffectDuration` | 被吸收后效果还能播多久才销毁 actor | 0.35 s |
| `AbsorbRadius` | 按住时的吸取半径 | 800 cm |
| `AbsorbPullSpeed` | 拉向玩家的速度（cm/s），球是**飞过来**而不是瞬移 | 1600 |
| `AbsorbArriveDistance` | 判定"到手"的距离 | 70 cm |
| `AbsorbAnchorOffset` | 球飞向的锚点偏移（胸口高度） | (0, 0, 40) |
| `OrbClass` | 自定义球的蓝图类；留空用 C++ 的 `AAscendEnergyOrb` | 空 |

## 代码结构

- `Source/ProjectAscend/Energy/AscendEnergyProfile.h/.cpp`：`UAscendEnergyProfile` 数据资产。
- `Source/ProjectAscend/Energy/AscendEnergyOrb.h/.cpp`：`AAscendEnergyOrb`。**无碰撞、不浮动、不自动拾取**；`PullToward()` 按最大步长朝目标做扫掠位移并返回剩余距离。外观有两种，由 profile 决定：
  - `OrbNiagaraSystem` 有值 → 隐藏球体、激活 `OrbFX`（挂在 root 上，跟着球走），用 `UsesNiagaraVisual()` 判断；
  - 留空 → 保持原来的自发光球体，`OrbMaterial` 走 `M_EnergyOrb`。
  - 两条路都建**同一个** `UMaterialInstanceDynamic`，所以 `OrbColor` / `OrbGlow` 对两种外观都生效；Niagara 这条路通过 `SetVariableMaterial("OrbMaterial", MID)` 把材质交给系统的 `User.OrbMaterial`，每层发射器都跟着同一个 MID 走。
  - `FinishAbsorb()`：被吸收时先隐藏球体、`Deactivate()` 效果，再按 `AbsorbEffectDuration` 延时销毁 actor（粒子属于组件，不是 actor，直接 `Destroy()` 会把余韵一起切掉）；`IsConsumed()` 保证这段余韵期内不会被第二次吸收。
- `Source/ProjectAscend/Energy/AscendEnergyEditorLibrary.h/.cpp`（`WITH_EDITOR`）：`BuildEnergyOrbSystem()` 用引擎的 `Minimal` 发射器模板各复制一份，补上 Sprite Renderer、`SpawnRate`/`SpawnBurst`、`InitializeParticle`、`SphereLocation`、`AddVelocity`、`Drag`、`Color`、`SolveForcesAndVelocity`，并把渲染器材质绑到 `User.OrbMaterial`；另有 `EnsureNiagaraSpriteUsage()`、`GetNiagaraEmitterCount()`、`HasNiagaraUserParameter()` 供脚本校验。
- `Source/ProjectAscend/Energy/AscendEnergyComponent.h/.cpp`：`UAscendEnergyComponent`，挂在 `AAscendCharacterBase` 上（所有角色都有），两侧职责用开关区分：
  - 敌人（`bDropsEnergyOnDeath = true`）：`AAscendCharacterBase::HandleDeathStarted()` 里调用 `DropEnergy()`，按 DA 在尸体周围生成球并用地板射线贴地；死亡只掉一次（`bIsDead` 已经挡住重复进入）。
  - 玩家（`bCanAbsorbEnergy = true`）：`SetAbsorbing(true)` 后每帧 `PullOrbs()`，只拉半径内的球；到手后 `GrantEnergy()` 加 `Mana`，加成功才销毁球（拿不到 ASC 时球留在原地，不会凭空消失）。
  - `EnergyProfile` 留空时回退到项目默认资产路径，所以纯 C++ 测试角色也能跑通。
- 输入：`IA_GamepadAbsorbEnergy` → **LT**（`Gamepad_LeftTriggerAxis`，按住生效）；控制器在 `BindCombatActions()` 里绑定 Started/Completed/Canceled 三个事件调用 `HandleEnergyAbsorbInput`。**技能3 挪到 RT**（`IA_GamepadSkill3` = `Gamepad_RightTriggerAxis`），**技能2（`IA_GamepadSkill2`）没有绑键**。

## 调试

| 开关 | 作用 |
|---|---|
| `ascend.Energy.Debug 1` | 画吸收半径（蓝色圆环）、范围内每个球的白圈与连线、范围外的球画灰圈 |
| `ascend.Energy.SpawnOrb [count] [distance]` | 直接在本地玩家前方生成能量球（默认 1 个 / 200 cm），不用等击杀就能看外观 |

每次生成球都会打一行状态日志（`orb ... fx_asset=... active=1 fx_visible=1`）：球自己看不见时先看这行，`fx_visible=0` 就是被父组件连带隐藏了。

运行时日志（每次都打）：

```
[AscendEnergy] BP_Archer_C_2 dropped 1 orb(s) worth 10.0 energy.
[AscendEnergy] BP_AscendPlayerCharacter_C_0 absorbed 10.0 energy; mana=10.0
```

## 脚本

| 脚本 | 用途 |
|---|---|
| `SetupElementalEnergy.py` | 建材质与 DA、把 `Mana` 初始化器改成 0、给敌人 BP 打开掉落、给玩家 BP 打开吸收（幂等，可重复跑） |
| `SetupElementalEnergyOrb.py` | 建 `M_EnergyOrbSprite` + `NS_EnergyOrb`，并写回 DA（幂等；重复跑不会叠发射器） |
| `VerifyElementalEnergy.py` | 只读校验：DA 参数、材质、`Mana` 两处初始值、各 BP 的掉落/吸收开关与 DA 引用 |
| `VerifyEnergyOrbWiring.py` | 只读校验：DA 的 `OrbNiagaraSystem` / `OrbMaterial` 是否落盘，写回后读回断言 |
| `InspectNiagaraSystemAsset.py` | 只读：材质的 BlendMode / 用法标记 / Emissive 来源、系统的发射器数与用户参数 |
| `RunAscendTests.py` | 另起一个 headless 编辑器跑自动化测试：`python Scripts/RunAscendTests.py [filter]`，默认 `Ascend.Energy`，退出码即结果 |
| `ProbePIEEnergy.py` | PIE 实测探针：杀怪 → 站到球边 → 按住吸收 → 报告球数量/吸收计数/**HUD 蓝条数值**，并可截图 |
| `ProbeOrbRender.py` | PIE 实测探针：报告每个球的 `uses_niagara` / `fx_asset` / `fx_active` / `fx_visible` / 缩放，并能用控制台命令现场生成球（动作读 `Saved/PieOrbProbe.txt`） |
| `InspectAbilitySetProperties.py` / `InspectAbilitySetInitializers.py` | 排查属性初始化器用的辅助脚本 |

`SetupCombatInput.py` 的 `GAMEPAD_OWNERS` 是手柄键位的唯一来源：**LT 归 `IA_GamepadAbsorbEnergy`**（按住吸收），技能3 在 RT，`IA_GamepadSkill2` 为空元组（不占键）。

## 验证

- 自动化测试 `Ascend.Energy.Defaults` / `Ascend.Energy.Drop` / `Ascend.Energy.Absorb`：
  - `Mana` 默认 0、`MaxMana` 100，DA 参数自洽（掉落半径 < 吸收半径、到手距离 < 半径）；
  - 掉落：开关关闭不掉、开启后按 `OrbsPerKill` 掉落、每个球携带 `EnergyPerOrb`、落在尸体 `DropScatterRadius` 内、第二次死亡不重复掉；
  - 吸收：松手不吸、按住后范围外的球纹丝不动、范围内球被吸收并消耗、`Mana` 正好增加一个球的量、吸到上限被夹住；**另含 PlayerState 回归**（玩家 ASC 挂在 PlayerState 上，必须走 `IAbilitySystemInterface` 才拿得到）。
- `Ascend.Combat` 六项回归 + `Ascend.Materials.ControllerLifecycle` 不受影响（`Ascend` 前缀全部通过）。
- 改动后重跑 `Ascend.Energy.*` 三项（`python Scripts/RunAscendTests.py`）：全部 `Success`，掉落/吸收数值与 `Mana` 夹取没有回归（`Absorb` 的"球被消耗"断言已按新语义改成 `!IsValid(orb) || orb.IsConsumed()`）。
- PIE 实测（`ProbePIEEnergy.py`）：击杀 `BP_Archer_C_2` → 掉落 1 个球 → 站到 80 cm → 按住吸收 → 球被消耗、`absorbed=1`、日志 `absorbed 10.0 energy; mana=10.0`；当时的自发光球体在实机可见（`Saved/Screenshots/WindowsEditor/EnergyOrbs.png`，**这张图是第一版球体外观，不是现在的 Niagara 效果**）。
- **HUD 侧实测**：探针直接读活的 HUD 控件（`unreal.WidgetLibrary.get_all_widgets_of_class` → `WBP_MainHUD`，它的父类就是 `UAscendAbilitySystemWidget`）：
  - 进入 PIE 未吸收时 `gauge_current = 0.0 / gauge_max = 100.0` —— 蓝条开局是空的；
  - 吸收一个球之后 `gauge_current = 10.0`（同一时刻 `health_current = 82.0`，说明读的确实是这一局的实时值）。
  也就是说"击杀 → 掉落 → 按住 RT → 蓝条从 0 涨到 10"这条链在实机上是通的，不只是属性层面的数字。
- Niagara 外观的校验：`M_EnergyOrbSprite` BlendMode=Additive、`bUsedWithNiagaraSprites=true`、Emissive 来源是 `Multiply`；`NS_EnergyOrb` 发射器数=2、暴露 `User.OrbMaterial`；DA 的 `OrbNiagaraSystem` / `OrbMaterial` 落盘后读回非空。
- **PIE 实测（`ascend.Energy.SpawnOrb` + `ProbeOrbRender.py`）**：`uses_niagara=true system=NS_EnergyOrb fx_asset=NS_EnergyOrb active=true fx_visible=true mesh_visible=false`，`fx_scale=0.72`（= `OrbRadius * 2 / 50`，说明 profile 半径确实驱动了效果大小）、`mesh_scale=0.36`。修复前同一探针读到 `fx_visible=false` —— 这就是"按 LT 能吸收但看不到球"的原因（见踩坑 11）。
- **画面本身仍未目视确认**：探针只能证明效果组件在跑、可见、尺寸正确，证明不了它在屏幕上好看。要判断球的观感还得在 PIE 里看一眼。

## 踩坑记录

1. **玩家角色没有挂在身上的 ASC**：玩家的 AbilitySystemComponent 在 `AscendPlayerState` 上，`Owner->FindComponentByClass<UAbilitySystemComponent>()` 拿到 null，吸了球却不加能量（球还会被吞掉）。现在 `GrantEnergy()` 先走 `IAbilitySystemInterface::GetAbilitySystemComponent()`，并且只有加成功才销毁球。这条已加进自动化测试。
2. **运行时属性初始值不看 CDO**：`InitMana(0)` 只影响 CDO，实机依旧满槽，因为 `AbilitySet_Player` 的属性初始化器写着 `Attribute.Mana = 100`。数据类字段 `FAscendAbilitySet_AttributeInitializer::{AttributeTag, BaseValue, bOverrideCurrentValue, CurrentValue}` 从 `EditDefaultsOnly` 改成 `EditAnywhere`，脚本才能改它。
3. **脚本里改资产数组中的 struct 要重建数组**：`get_editor_property()` 交出的是结构体**拷贝**，就地 `set_editor_property` 会静默丢失；必须新建 `unreal.AscendAbilitySet_AttributeInitializer()` 重新组装后整体写回，并读回断言。
4. **PIE 运行中保存资产会失败**：PIE 期间编辑器占着资产文件，`save_loaded_asset` 返回 False（表现为"保存失败"断言）。跑写入类脚本前先结束 PIE。
5. 编辑器开着编译只会生成 `UnrealEditor-ProjectAscend-000N.dll`（模块加载器不认），改代码前先 `SaveAndCloseEditor.py`。
6. **Niagara 的用户参数里放对象要用 `SetUObject`**：`FNiagaraParameterStore::SetParameterValue<UMaterialInterface*>()` 会命中 `check(Param.GetSizeInBytes() == sizeof(T))` 直接崩编辑器（第一次跑 `NS_EnergyOrb` 构建脚本就是这么挂的）。引擎自己（`UNiagaraComponent::SetVariableMaterial`）走的也是 `SetUObject`。另外 `UNiagaraSystem::GetExposedParameters().AddParameter()` 只登记参数，不写值。
7. **保存中崩一次会留下"幽灵包"**：包对象已经登记进 Asset Registry、但 `.uasset` 没落盘，于是 `does_asset_exist()` 返回 true、`load_asset()` 返回 None、`delete_asset()` 失败、`CreateAsset()` 又报"已存在"——这条路在那个 session 里再也建不出资产。`SetupElementalEnergyOrb.py` 里的 `clear_phantom_package()` 会把这个空包 rename 到 `/Temp` 释放路径。
8. **删资产前要断开数据资产的引用**：DA 还指着 `NS_EnergyOrb` 时 `delete_asset()` 直接失败；脚本先把 DA 上的 `orb_niagara_system` / `orb_material` 清空，最后再写回。
9. **编辑器 viewport 截图拿不到画面**：`AutomationLibrary.take_high_res_screenshot` 在这个会话里没有产出文件（编辑器窗口不在前台），所以 Niagara 效果只做到了资产层校验；要看画面得在 PIE 里人眼确认。
10. **`MaterialEditingLibrary` 没有"按参数名找表达式"的接口**：`get_material_expressions` 不存在，`get_material_default_scalar_parameter_value` 只认 `UMaterial`（不认 `UMaterialInterface`）。所以脚本对参数只做读取校验，不靠遍历节点。
11. **【球看不见的真正原因】`SetVisibility(false)` 会连带隐藏子组件**：`OrbFX` 挂在 `OrbMesh` 下面，切换成 Niagara 外观时写的是 `OrbMesh->SetVisibility(false, true)` —— 父组件隐藏会把整棵子树一起隐藏，于是 Niagara 组件 `IsActive()==true`、粒子照常在算、但一个像素都不画，日志里也没有任何报错。改成 `OrbMesh->SetHiddenInGame(true)`（只藏网格、不动组件的可见性）后 `fx_visible` 从 false 变 true。**教训**：判断"效果到底有没有在画"要看 `fx_visible`，不能只看 `IsActive()`。
12. **`Programs.ProjectAscend.uproject` 之外还要注意编译前后编辑器进程**：用 `RunEditorPython.py` 跑写入脚本时，如果编辑器是在旧 DLL 上启动的，脚本会作用在旧代码上（本轮就因为这点多绕了一圈）；改完 C++ 一定要 `SaveAndCloseEditor.py` → `Build.bat` → 重新拉起编辑器，再跑脚本。

## PIE 待确认

1. **能量球外观**：`NS_EnergyOrb` 是柔光核心 + 迸发颗粒的两层结构，尺寸/亮度/颜色是否合适——`OrbGlow`（亮度）、`OrbRadius`（大小）、`OrbColor`（颜色）都在 DA 上，效果内部参数要改就打开 `NS_EnergyOrb` 调 `OrbCore` / `OrbMotes`；
2. 吸收手感：800 cm 半径 + 1600 cm/s 拉球速度是否合适（想更"吸尘器"就调 `AbsorbPullSpeed`，想吸更远调 `AbsorbRadius`）；
3. 掉落节奏：每只怪 1 球 = 10 点、LeapSlam 20 点（两球一次技能）是否符合预期；
4. 被吸收的瞬间是否需要一个"收缩/爆开"的收尾表现（现在只是 `Deactivate()` + 0.35 s 余韵）；
5. 是否需要"能量上限满了就不再吸收/给提示"的表现。

## 变更记录

2026-09-19（十）：能量球外观从自发光球体换成 Niagara。
- 新增 `M_EnergyOrbSprite`（从 `M_EnergyOrb` 派生：Additive + 径向衰减 + `Color`/`Glow` 参数）与 `NS_EnergyOrb`（`OrbCore` 常驻柔光 + `OrbMotes` 迸发小颗粒，两层共用一个 MID 材质）。
- `UAscendEnergyProfile` 新增 `OrbNiagaraSystem` / `OrbGlow` / `AbsorbEffectDuration`；`AAscendEnergyOrb` 新增 `OrbFX` 组件与 `UsesNiagaraVisual()` / `IsConsumed()` / `FinishAbsorb()`，球体与效果共用同一个 MID，`OrbNiagaraSystem` 留空即回到球体外观（`M_EnergyOrb` 未改，只补了 Niagara sprite 用法标记）。
- 吸收流程从"立即 `Destroy()`"改成"隐藏 + 停发射 + 按 `AbsorbEffectDuration` 延时销毁"，`PullOrbs()` 跳过 `IsConsumed()` 的球，避免余韵期内被重复结算。
- 新增 `UAscendEnergyEditorLibrary`（`WITH_EDITOR`，`AscendEnergyEditorLibrary.h/.cpp`）与 `SetupElementalEnergyOrb.py` / `VerifyEnergyOrbWiring.py` / `InspectNiagaraSystemAsset.py`；`ProjectAscend.Build.cs` 的编辑器依赖加了 `NiagaraEditor`。
- `Ascend.Energy.*` 三项自动化测试重跑全部通过。

2026-09-19（九）：吸收键位由 RT 改到 LT。
- `IA_GamepadAbsorbEnergy` 重新绑定到 `Gamepad_LeftTriggerAxis`；LT 原来的技能3 挪到 RT，两个扳机对调（技能2 仍空键）。只改输入映射数据，代码无需改动（控制器按资产名绑定）。
- `SetupCombatInput.py` / `VerifyCombatInput.py` 的归属表与断言同步更新，校验通过：`IA_GamepadAbsorbEnergy = Gamepad_LeftTriggerAxis`、`IA_GamepadSkill3 = Gamepad_RightTriggerAxis`，手柄键互斥。

2026-09-19（八）：元素能量玩法首版。
- 新增 `UAscendEnergyProfile`（`DA_EnergyDrop`）、`AAscendEnergyOrb`、`UAscendEnergyComponent`，挂在所有角色上；敌人击杀掉落、玩家按住 RT 吸收。
- `Mana`（蓝条）初始值改为 0：C++ 默认值与 `AbilitySet_Player` 初始化器两处都改，并加校验脚本断言。
- 输入：新增 `IA_GamepadAbsorbEnergy` → RT，技能2 解除绑定（`GAMEPAD_OWNERS` 里留空）。
- 新增 `ascend.Energy.Debug` 调试绘制、`Ascend.Energy.*` 三项自动化测试（含 PlayerState 回归）、`SetupElementalEnergy.py` / `VerifyElementalEnergy.py` / `ProbePIEEnergy.py`。
- PIE 实测跑通完整循环：击杀掉落 → 按住吸收 → `mana=10.0`。
