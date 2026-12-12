# 局内流派

Saber 在主城选择风、雷、水、火或土元素进入 SkyCity 后，开启对应的局内流派；其他职业保留原流程。首套 **Fire / EmberSword（余烬剑）** 通过轻击每个有效伤害窗口给敌人叠 1 层余烬，默认上限 5 层、持续 6 秒；普通重击消耗至少 3 层余烬引爆。余烬不是 DOT。启用场景资源 Profile 后，叠余烬也需要先收集火资源。

Combat / Elite 房首次清理后暂停三选一，精英在存在可选质变时保证提供一个；Start / Rest 不发升级，Boss 直接结算。I / 手柄 Menu 查看构筑，方向键或左摇杆选择，A / Enter 确认，鼠标可点击。奖励必须领取；构筑页可用 B / Esc 返回。结算提供新种子再开或返城，本局升级清空，既有元素选择与亲和力保留。暂不实现磁盘续局、洗点、重抽及永久属性成长。

## 内容组织

- `UAscendBuildCatalog` 保存 **BuildDefinition 数组**，不是 Element → 单个流派的映射。
- 每个 `UAscendBuildDefinition` 有唯一 `BuildId`、职业和元素筛选、独立 `RuntimeClass`、独立升级列表。
- 同为 Saber + Fire 的多个流派会同时成为开局候选，选择后只从该流派的升级池抽取。一个候选时自动开启。
- `UAscendBuildRuntime` 每局单独实例化。清房、UI、结算、新局不依赖余烬规则；战斗通过已确认命中、成功闪避、技能实际提交事件通知当前 Runtime。
- `UAscendBuildUpgrade` 定义唯一升级 ID、分支、最大等级、分支等级门槛与指定前置。Parameters 的 X/Y 是第 1/2 级的**总效果**，不是增量。RankDescriptions 写明各级实际效果。
- OwnedRanks、随机流、待选奖励、标记、延迟爆炸均为局内运行状态，不写回共享 DA。重复开窗不重抽，选择提交后立即清空奖励，防止双击重复领取。

## 增加第二套火系 Saber

1. 若核心规则不同，实现新的 `UAscendBuildRuntime` 子类及需要的 Definition 子类。`SupportsDefinition` 校验该 Runtime 必需的配置，`Shutdown` 撤销其全部持续效果和表现。只换数值/奖励组合时可以继续使用现有规则类。
2. 新建 DA，使用不同的 BuildId，例如 `Saber.Fire.FlameDance`；职业仍为 Saber、元素仍为 Fire，指定自己的 RuntimeClass 与 Upgrades。
3. 将新 DA 追加至 `/Game/Roguelike/DA_BuildCatalog` 的 Builds。无需改 SkyCity、奖励选择或结算代码。
4. 为新规则编写核心循环及取消/死亡/重开清理测试。不要把新的火系机制塞进 ElementComponent 或以元素作为流派唯一标识。

## 余烬剑资产与验证

核心规则：`/Game/Roguelike/Saber/Fire/EmberSword/DA_EmberSword`。12 个常规升级和 3 个质变在同目录的 `Upgrades` 子目录。Setup 脚本只创建缺失资产、向目录追加内容，不覆盖已调节的 DA。

```
python Scripts/RunEditorPython.py Scripts/SetupEmberSwordBuild.py
python Scripts/RunEditorPython.py Scripts/SetupEmberSwordHub.py
python Scripts/RunAscendTests.py Ascend.Roguelike
python Scripts/RunEditorPython.py Scripts/VerifyEmberRunFlowPIE.py
python Scripts/RunEditorPython.py Scripts/VerifySceneElementBuildsPIE.py
```

爆炸使用独立非刀刃 causer，并保留玩家 instigator/ASC 归属。伤害仍通过 GAS、敌我和遮挡检查，多个史莱姆代理按 Actor 去重；爆炸本身不发布直接攻击事件，因此不会再次叠层、切割或递归引爆。满层延迟爆炸在 Reset/Shutdown 后取消，追加爆炸致死也不再触发击杀传印。支持扩展的伤害回调同步结束或替换流派，旧 Runtime 会停止续用。PIE 测试库只在当前游戏视口/流派界面拥有 Slate 焦点时发送 Slate 事件，不发送操作系统按键。

StarterMap 原先没有元素选择结晶；入口脚本只在缺少火结晶时于出生点与传送门之间补放一个，保留已有布置。主城 A 使用既有元素交互，天空城 I/Menu 使用新的构筑窗口，两者不混用。`/Game/Roguelike` 已加入打包资源目录，动态加载的流派内容不会仅在编辑器可用。

## 五系场景资源流派

`Scripts/SetupSceneElementBuilds.py` 追加四套独立内容，每套包含 12 个可升两级的普通升级、3 个对应分支累计 3 级解锁的质变，以及单独的表现材质。重跑仅补缺失资产与目录项，已有调参不会被覆盖。

- Wind / `Saber.Wind.GaleSword` 御风剑：聚集风源后携风移动、闪避蓄势，重击放剑风，技能形成风袭或风眼。
- Thunder / `Saber.Thunder.ConduitSword` 引雷剑：轻击花电荷建立导电标记，重击、技能释放雷链，实际水面与潮湿敌人参与导电。
- Water / `Saber.Water.TideSword` 回潮剑：从真实水域聚水，轻击挂湿，重击剑流返程回收，技能推拉控场，地面有限水迹可用聚集键回收。
- Earth / `Saber.Earth.StoneSword` 御石剑：剑击碎岩后聚集石片，石片同时承担护盾耐久与投射弹药；上限 6 片，伤害超过护盾余量时扣除角色生命。

四套 DA 分别位于 `/Game/Roguelike/Saber/{Wind,Thunder,Water,Earth}/{GaleSword,ConduitSword,TideSword,StoneSword}/DA_*`；各目录的 `Upgrades` 调整升级参数，Definition 的 `Rules` 调整本流派基础成本、伤害、范围、速度、持续时间与回收比例。相同职业、相同元素仍可追加另一套 BuildId、Runtime 和升级池，不会覆盖这些规则。

四系 Definition 的 `Presentations` 按 Carry、Weapon、Projectile、Field、Link、Impact、Mark 配置网格、Niagara、材质、缩放和颜色；水带、风流线与短电弧可使用程序化形态，土片使用真实岩石网格。相同元素的不同流派可以分别配置外观，`bShowWorldLabels` 默认关闭。

每个 BuildDefinition 可以引用 `/Game/Roguelike/Elements/DA_Resources_*`。此 Profile 管理容量、采集速度、距离、遮挡和各技能的制造配方；Mana 蓝条与随身元素库存是两种资源。启用 Profile 的新局给 10 蓝，库存从 0 开始；蓝只用于实际技能制造，制造在场景生成有限数量的源，之后仍需聚集。未引用 Profile 的测试或旧规则继续使用原有逻辑。

资源外观由 Profile 的 `SourceMesh / SourceMaterial / SourceNiagara`、`WaterMaterial`、`GatherNiagara` 和对应缩放、采集表现寿命控制；晶簇使用 `EnergyCrystalMesh / EnergyCrystalMaterial`。局部风的 Motor、寿命和启动距离分别由 `LocalWindMotorProfile / LocalWindLifetime / LocalWindActivationRadius` 控制。技能造水表现为贴地水迹，火、电、风使用对应特效；配置了采集特效时，特效从实际资源位置移向角色。世界源标签默认隐藏。

首版风、雷、水、火随身容量 12，土 6。三档制造为 10 蓝→3 单位、20 蓝→5 单位、30 蓝→8 单位，均可分别在 DA 改动。火源点燃、水源实际灭火会支付世界源数量；没有火可灭时造水不额外扣水。风、雷、水基础重击消耗 2 单位，雷轻击标记消耗 1 电，初始制造即可尝试标记后放电。最低蓝耗技能按元素配置：风旋转、雷居合、水旋转、火居合、土大招。技能按键沿用实际职业映射，HUD 从当前输入标签、技能槽和 Recipe 读取名称与蓝耗，不能假定相同物理键对应相同 SkillSlot。

按住 LT 同时吸收普通蓝球与本元素场景源；松开立即停止。安装脚本会检查 IMC_Default，保留已有聚集键，缺少时才从未占用的 F / C / V / G 选择一个绑定到同一个 `IA_GamepadAbsorbEnergy`，不挪用既有技能。HUD 显示实际绑定的键盘键、库存/容量、当前蓝和三项制造成本。零蓝时可普通剑击碎一次性晶体，再按聚集键吸收其 10 蓝球，重新开始制造链。

SkyCity 复用场景中真实的中小型 Boulder 岩石作为可碎节点，刀窗命中击碎后隐藏对应实例并移除其碰撞，产生有限石片；大型 Landmark、Cliff 和岛体保持完整。可碎节点在自然岩石中按房分配，不额外摆放占位岩块；回访不恢复。天然水按实际渲染水面的三角形注册，采集和灭火遵守真实边界、遮挡与有限数量。Combat、Elite、Boss 房的一次性能量晶体使用真实晶簇，破碎仅掉落一次 10 蓝球；可燃草被真实点燃后才可采集火，并消耗有限燃料。

风息草甸、长风林地和望风石岬战斗房可生成局部强气流，接近后启动，数量与持续时间有限；全图背景风不提供库存。已撤除天然雷源，雷系仍可通过技能制造短暂电荷。有限源耗尽后消失，EnterRoom 不重生资源，新局与离开关卡统一清理。全局最多 256 源，自然源最多 224；预留各房水面、晶体和局部风后再按房分配可碎岩石预算，每房最多 8 个节点，保留至少 32 个动态槽位供制造和剑流水迹使用。

## SkyCity 传送与地图

岛间入口使用传送石台、符文与信标，站上石台不会自动传送。靠近当前房间内、位于屏幕中且处于角色前方的可用石台时，最近的目标获得唯一聚焦；按 E / 手柄 A 传送。只有成功聚焦可用台时，该次输入优先交给传送并清理战斗输入，不同时释放原技能或扣制造蓝；没有可用聚焦台时，E 沿用原技能输入，A 沿用跳跃输入。传送有短暂淡入淡出、音效和到达冷却。

战斗未清理、奖励未领取或构筑界面未关闭时，石台保持封印并显示原因。石台与 HUD 共用普通、精英、休息、首领、起点和返城的房型符号与颜色，并区分未探索、已访问、已清理及上下行；已清理入口保留返回状态。

进入一座岛后揭示同层直接邻接岛的房型，未发现的远处节点和路线仍受迷雾遮蔽。小地图和 M / Tab / 手柄 View 展开地图只显示当前层已知内容；当前房间入口在屏幕内显示房型标记，屏幕外在范围内显示边缘方向与米数，不揭示远处未知图结构。

## 安装与验证

安装与验证顺序：

```
python Scripts/RunEditorPython.py Scripts/SetupSceneElementBuilds.py
python Scripts/RunEditorPython.py Scripts/SetupSkyCityResourcePresentation.py
python Scripts/RunAscendTests.py Ascend.Roguelike
python Scripts/RunEditorPython.py Scripts/VerifySkyCityPresentationPIE.py
python Scripts/RunEditorPython.py Scripts/VerifyEmberRunFlowPIE.py
python Scripts/RunEditorPython.py Scripts/VerifyTravelPlatformVisualPIE.py
python Scripts/RunEditorPython.py Scripts/FinishSkyCityPresentationEditor.py
```

流派安装输出 `Saved/SceneElementBuildsSetup.json`。外观安装脚本补齐资源与表现配置，保留已填 DA 引用和已有表现项，输出 `Saved/SkyCityResourcePresentationSetup.json`。

`VerifySkyCityPresentationPIE.py` 复用五系真实输入与战斗流程，额外检查真实岩石、制造源和携带形态、传送石台及封印，以及实际 E / A 传送时不攻击、不扣蓝。报告输出 `Saved/SkyCityPresentationPIE.json`，同时更新 `Saved/SceneElementBuildsPIE.json` 并保存带 HUD 截图。逐系通过主城实际 A 交互进入，使用已制作角色、自然房间源、真实技能蒙太奇/提交、真实刀窗碎晶体与岩石、Enhanced Input 聚集、资源约束下的攻击、清房领奖与跨房回访。测试显式使用固定种子、移动玩家/敌人的位置与暂停 AI；Enemy.Die 只用于解除回访门锁，不作为战斗伤害证据。测试不直接加库存、伪造命中、调用源破碎或注入直接伤害。需查看本次生成报告与截图确认结果；JSON 功能通过后仍不能据此声称完成手柄硬件或美术效果验收。
