# 天穹庭首章旅程

本轮制作第一章天穹庭：从固定旅站出发，沿连续步行道路、悬桥和可选支路探索；修复两处旅路，完成天空城侧殿首通，开启降阶门，实际进入镜潮庭的远景落脚平台。镜潮庭入口可以返回天穹庭，本轮不展开完整水之层。

新生物、新卷轴技能、料理经营、联机与元素反应迁移不在本轮范围。侧殿复用现有敌人、战斗和 Saber 流派。固定世界探索不自动启用地牢构筑或场景元素库存。

## 地图与配置

- `/Game/Maps/Journey/L_Tianqiong`：正式旅程起点，包含旅站、风车村、两处修复、侧殿入口、降阶门和两条记录支路。
- `/Game/Maps/Journey/L_SkyCitySideHall`：独立短遗迹，约 5–7 房、1 个子层；安装默认 6–7 个岛屿房间。内部使用现有随机地牢流程，清理首领记录永久首通。
- `/Game/Maps/Journey/L_MirrorTideEntry`：下降后的水之层入口远景与可行走落脚平台，带返回天穹庭降阶门的交互点。

四个主要 DA 均位于 `/Game/Journey/Tianqiong`：

- `DA_TianqiongJourney`：章节与地图引用、稳定交互点 ID、修复和首通条件、独立镜潮落点、坠落伤害比例与恢复深度。
- `DA_TianqiongTerrain`：固定首章地形、连续道路与桥梁、建筑、植被及场景资产配置。
- `DA_MirrorTideEntryTerrain`：镜潮庭观景平台、岸线、水面与远景配置。
- `DA_SkyCitySideHall`：独立侧殿的单子层布局、房间数量和原有遭遇配置；不覆盖原天空城 DA。

三张新地图使用独立的 `/Game/Journey/Tianqiong/BP_JourneyGameMode`，基础玩家职业为 Saber。五种元素均可在旅站选择；没有已有选择的新旅程以 Wind 为安全默认。在大世界的旅程菜单或旅站打开「选择角色」，可选择剑士、拳师、弓箭手。确认不同职业后从当前已激活旅站出发，进入遗迹和续读存档时生成该职业的玩家蓝图。

原 `StarterMap`、`DevelopmentMap`、原天空城地图与配置保持各自入口和流程。只有通过新旅程侧殿入口开启的上下文才会桥接章节首通、失败和返回落点；单独进入原天空城不会获得天穹庭章节进度。

## 稳定 ID 与章节条件

存档使用稳定 ID，显示名称可以修改，已发布 ID 不应随美术命名或地图 Actor 名称变化：

- 章节：`Tianqiong`；地区：`Wind`；遗迹：`SkyCitySideHall`。
- 起点营地：`Camp.WindwayStation`，新旅程默认已激活。
- 中途营地：`Camp.SuspensionLookout`，激活后成为最近归营点。
- 必要修复：`WindwayWest`、`LiftEast`。
- 遗迹入口：`SkyCitySideHall`。
- 降阶门：`Gate.MirrorTide`。
- 主路记录：`Record.WindmillVillage`；支路记录：`CloudOverlook`、`OldLift`。
- 镜潮独立落点及返回交互：`Arrival.MirrorTide`；返回目标为 `Gate.MirrorTide`。

两处修复与遗迹首通的完成顺序不限，三项目标全部完成后永久开启下降。重访遗迹、再次失败或退出本次构筑，都不会重锁已经完成的章节。记录支路不参与必需开门条件。

交互点保存章节局部位置；最终地面高度由地形 Actor 查询。镜潮使用 `DescentArrivalPoint` 独立配置落点，不能把它当作天穹主地图中的一个普通点。

## 操作

- `E / 手柄 A`：与当前聚焦的营地、修复、记录、遗迹入口、降阶门或返回点交互。成功交互时优先消费该次按键，避免同时跳跃或释放职业技能。
- `M / Tab / 手柄 View`：在固定世界展开或收起旅图；地牢内沿用原天空城地图操作。
- `Esc / 手柄 Menu`：固定世界的旅程菜单，提供继续、返回旅站与新旅程；在营地交互也可打开休整菜单。
- 地牢内 `Esc` 打开旅程菜单以主动撤离；`I / 手柄 Menu` 沿用构筑查看，清房奖励与结算沿用原流派界面。
- 菜单支持鼠标、上下键 / W/S、十字键或左摇杆；`Enter / A` 确认，`Esc / B` 返回。开始新旅程需要单独确认覆盖。
- 元素结晶沿用原 `A` 选择交互；附近有效结晶优先于跳跃。聚集、攻击、技能与闪避沿用当前职业映射。

## 永久保存与地牢边界

默认只有一个本地旅程槽 `ProjectAscendJourney`，桌面存档位于 `Saved/SaveGames/ProjectAscendJourney.sav`。保存版本、章节 ID、当前已激活营地、修复、遗迹首通、永久下降状态、所选职业与元素。修复、营地和首通变更先成功写盘，再提交内存状态；写入失败会向流程返回错误。

没有存档时可以创建起点已激活的新旅程。已有存档读取失败、版本不支持或关键数据无效时禁止自动覆盖，界面显示错误；只有明确确认“新旅程”才允许替换。新旅程清空原章节进度与营地记录，恢复 Saber / Wind 初始选择。

继续旅程从最近已激活营地恢复。地牢的房间状态、随机种子上下文、临时升级和随身元素库存不写入永久存档；退出游戏后不续本次 run，再进遗迹会开始新的远征。

侧殿成功或主动撤离返回其入口，死亡返回当前已激活营地；离开地牢清除临时 Build 与库存，返回时重建 / 恢复玩家并设满生命、Mana 10。跨图返回落点是会话中的一次性 Arrival，应用后消费，不作为下次启动的地牢续局数据。

固定世界坠落恢复到最近安全地面，默认扣最大生命的 10%；致死时按归营流程处理。比例和恢复深度由旅程 DA 配置。基础层只管理状态、存档和 Arrival，实际切图、角色清理与恢复由 `AscendJourneyDirector` 负责。

## 安装与验证

从项目根目录执行：

```text
python Scripts/RunEditorPython.py Scripts/SetupTianqiongJourney.py
python Scripts/RunEditorPython.py Scripts/PolishTianqiongJourney.py
python Scripts/RunAscendTests.py Ascend.World.Journey
```

安装脚本创建本轮拥有的地图、DA、GameMode 与场景布置，重跑保留已有内容和手工调参，不把旧地图改造成新首章。日常通过四个 DA 和新地图迭代，不需要重跑历史天空城初始化脚本。

原生过滤器覆盖旅程定义、稳定 ID、永久进度顺序与保存保护、地牢上下文和返回边界，以及固定地形相关规则。草甸修订后当前 14 项旅程测试通过；先前完整相关回归 66 项通过，后续地形与初始化修复分别运行对应回归。

`Scripts/VerifyTianqiongJourneyPIE.py` 已通过 18 项完整流程检查，包括 E/Y 入口优先、元素选择自动保存、坠落恢复、侧殿成功 / 撤离 / 死亡、两处修复加首通开门、三桥实际移动输入、镜潮往返、全新 PIE 会话读盘继续，以及取消新旅程保留进度。测试在 PIE 前配置独立 GUID 槽，结束还原设置；没有把测试进度写进正式旅程槽。清房与死亡使用 `Enemy.Die` / 角色死亡、房间定位 fixture，不代表真人击败首领；移动使用真实 Enhanced Input，菜单用 Slate 输入，未声称物理手柄验收。编辑器将视口 Esc 保留为停止 PIE，因此地牢暂停页由流程入口 fixture 打开，其导航与关闭仍用 Slate；正式游戏 Esc 绑定保持在旅程 Director。

`Scripts/VerifyJourneyPresentationPIE.py` 单独检查最终道路、桥面和两条旅图支路的画面。`Scripts/FinishTianqiongJourney.py` 校验三图、四个 DA、五系 75 个升级和史莱姆 128 粒子配置，并保存后打开正式起点。验收 JSON 与截图位于 `Saved/TianqiongJourney*.json` 和 `Saved/Screenshots/Journey_*.png`。美术目前为现有资产搭建的地形首版；镜潮庭仅包含入口与远景，未制作下层完整世界。

## 地形与草甸修订（2026-10-22）

本轮暂停建筑制作。`DA_TianqiongTerrain.GenerateArchitecture` 默认为 false，旧旅站房屋、村屋和风车占位 Actor 保留但隐藏；营地、章节交互点、道路及桥梁继续可用。

天穹庭通过 `DA_TianqiongTerrain.SkyCityVisualSource` 引用原 `DA_SkyCity`，复用 `sm_grass_01/03`、原草材质映射、草高、宽度、阴影及 60–85 米剔除。两组 HISM 以抖动网格优先覆盖路线两侧，随地面高程落根并避开道路、交互空间、岩石及悬崖边缘；无碰撞、无逐帧生成。草量和分布仍由地形 DA 的 `GrassBudget`、`GrassSpacing`、`GrassCoverageWidth` 控制。`GrassHeight` 和 `GrassCullDistance` 仅在未配置共享源时使用。

岛岸由边界裁切消除整格台阶；草甸有缓坡起伏，主路和交互区域保持可走。主路宽 600cm、支路 450cm，沿线轻微曲折；土路在桥面占地内裁掉，桥头真实碰撞地面顺接下垂桥面。地面、岩壁和道路使用 SkyCity 原材质。地面仅关闭 SkyCity 专属放射路遮罩，并通过与可见顶面完全相同的静态代理写入运行时 RVT，让原草材质从脚下地面取色。

`Scripts/SyncTianqiongSkyCityVisuals.py` 从当前保存的 SkyCity 地图复制原 LevelVisuals、天空、Wave motor 和 WindField，直接引用原光照 DA 与 `DA_WindWave_SkyMeadow`，不重写共享资源参数。`UpgradeTianqiongMeadowArt.py` 现在是该脚本的兼容入口，不再生成独立草材质；`SetupTianqiongWaveWind.py` 只同步原风场。日常改地形 DA 后运行 `Scripts/FinishTianqiongMeadow.py` 重建保存。

`Scripts/VerifyTianqiongSkyCityVisualsPIE.py` 在独立旅程存档中检查两种原草模型、地面 RVT、GPU 风场绑定、原光照全部属性、Wave 随时间变化，以及风场随角色跨越整章移动，并保存近处和远处游戏画面。

`Scripts/VerifyJourneyMeadowPIE.py` 检查草甸、三桥正向真实移动及营地交互；`Scripts/VerifyJourneyTerrainReviewPIE.py` 检查三桥双向通过，并保存常规游戏镜头与明确标记的临时地形检查镜头。两者均使用独立旅程存档，截图位于 `Saved/Screenshots`；临时检查镜头不修改正式游戏相机。
