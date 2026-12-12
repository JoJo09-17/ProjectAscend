# 元素龙敌人

现有 `/Game/Blueprints/AI/BP_ElementalDragon` 是火龙。五种独立蓝图位于 `/Game/Blueprints/AI/Dragons/BP_Dragon_{Wind,Thunder,Water,Fire,Earth}`，拖入有 NavMesh 的关卡即可。使用新资源中的 Toon 模型（0.8 倍），没有添加攻击特效；远程是普通球形弹体。玩家的锁定、近战、远程伤害均沿用现有敌人类型与 GAS。

## 行为

- 无目标时呼吸、左右观察、嗅闻、抓挠；进入视野或贴近时警戒。
- 按距离走跑追击，中距离吐球，贴身在咬击与左右爪击之间选择，侧后方允许甩尾。
- 每招有冷却，刚用过的招式降低再次选择权重；攻击后留出恢复时间，概率后撤调整距离。
- 攻击前段有限转向，随后锁定方向，给玩家侧移和闪避的机会；球不会追踪玩家。
- 受击会打断当前攻击并取消未释放的球与伤害窗口；受击反应本身有间隔，避免无限硬直。
- 目标死亡、长时间遮挡或超出巢穴半径后返巢；不瞬移、不自动回血。
- 死亡停止 AI 与移动，保留倒地动画末帧，延时移除。
- 中距离交战会起飞，悬停/前后飞行调整射程，空中吐球后降落回到地面战斗。起飞前探测头顶空间；下降检查地面、胶囊净空与 NavMesh，受阻会重选落点。
- 空中受击使用专用恢复动画，保持飞行高度并取消旧攻击；失去目标先降落再返巢。空中死亡使用重力坠落，触地后播放着地死亡动画。

## 调整入口

- `/Game/Combat/ElementalDragon/Elements/DA_Dragon_{Wind,Thunder,Water,Fire,Earth}`：继承现有 `AscendMeleeProfile`，直接绑定 `MeleeCombat.Profile`。通用受击蒙太奇、受击间隔、全局攻速、动画类，以及龙特有的 AI/近战配置均在这里。吐球参数使用通用 `EnemyRangedAttack`。
- `DA_ElementalDragon_Abilities`：现有 AbilitySet 类型，初始化 Health/MaxHealth（900），授予项目通用死亡能力；不再在角色代码里覆盖血量。
- `DA_ElementalDragon_Projectile`：现有 ProjectileProfile 类型，使用球模型，配置寿命、大小、材质与重力。
- 血条复用 `/Game/UI/WBP_WorldHealthBar`，绑定本敌人的 ASC，受击即时更新，死亡隐藏；能量掉落复用 `DA_EnergyDrop`。
- `Hit Reaction Material` 已写入 `/Game/Materials/DA_HitReact_Enemy`，使用对应五行 Toon 身体材质的 Rim 参数。每次实际扣血都会从头播放一次，连续伤害刷新同一层效果，不叠加；不受受击动画冷却或动画缺失影响。地面和空中共用此规则，死亡清理效果。
- DA 的 `Flight` 分类：开关、高度、速度、起飞距离、首次延迟、飞行时长/冷却、绕行距离、避障探测和降落重试；`Flight|Animation` 配置起飞、降落、空中受击及坠落死亡蒙太奇。
- 同目录 `Montages/AM_Dragon_*`：`DragonCombat` Notify 轨道决定实际命中窗口与吐球时点，随 Montage 播放速度同步。
- `ABP_ElementalDragon`、`BS_Dragon_Ground` / `BS_Dragon_Flight`：有符号速度驱动地面/飞行动画，`DragonSlot` 覆盖全身动作；`DragonAirSlot` 仅覆盖颈部及其子骨骼（头、嘴），空中吐球时翅膀持续扇动。
- 实例的 `Draw Combat Debug` 显示近战判定球；`Dragon State`、`Dragon Target` 可观察当前 AI 状态。

## 维护与校验

原始动画直接引用现有龙骨架，没有重定向到 Manny。移动使用已校验的 In_Place 动画，原始资源不做轨迹改写。嘴、爪和尾判定跟随骨骼，单次攻击对每个目标只伤害一次，遮挡物阻止命中。

模型相对旋转必须为 `Pitch=0, Yaw=-90, Roll=0`。Unreal Python 的 Rotator 使用具名参数，避免把水平转向写成俯仰。配置脚本也修复已放置实例中旧版本的俯仰补偿与胶囊埋地。角色原点位于胶囊中心，放置时应在地面上方约 112cm；`RepairDragonPlacement.py` 可单独修正埋地实例，不重置战斗调参。

编译模块后，在 Unreal Python 执行本目录 `SetupDragon.py` 可重建专用资产；它会覆盖此敌人的默认调参，应在手工调整前使用。`VerifyDragonAssets.py` 验证引用、Slot、骨盆原地轨迹和循环首尾，并输出 `Saved/ElementalDragonAssets.json`。`Ascend.Combat.Enemy.ElementalDragon` 自动化测试覆盖目标获取、距离选择、移动锁、重复/过期 Notify、取消、真实 GAS 受击、近战单次命中、返巢和死亡。

`SetupDragonFlight.py` 可单独补齐飞行与受击材质配置，保留已有地面攻击调参。飞行使用胶囊扫掠与局部转向避障，降落回到地面 NavMesh；没有引入通用的三维导航网格。代码与资产测试不能代替手动手感验收：请用快速连按、提前输入、窗口内输入、停止输入和闪避取消，分别试近身与远程交战。

当前验证：Development Editor 编译通过；`ElementalDragon` 与 `ElementalDragonFlight` 专项测试通过，覆盖共用受击材质参数、血条、受击打断/解锁、低顶阻挡起飞、实际胶囊升降、空中攻击隔离、失去目标降落与坠落死亡。地面和飞行循环轨迹校验通过。PIE 已自动跑通起飞→飞行→三次空中攻击→降落，以及独立的空中死亡→坠落→地面死亡流程（`Saved/DragonFlightPIE.json`、`Saved/DragonFlightDeathPIE.json`）。2026-09-22 新增 `HitMaterialPerDamage` 验证动画冷却内连续扣血重播、不叠层、单次结束、零伤害/回血不触发及没有受击动画时仍可播放。完整 `Ascend.Combat` 回归 16 项中 15 项通过；既存 `Dummy` Niagara 命中效果断言仍失败。受击材质基线测试已修正此前伤害遗留效果未清理的测试准备问题并通过。尚未人工实机验收本次连续受击的视觉手感。


## 五行起飞技能与龙吼

复用 `Combat/Elements/AscendElementTypes.h` 的统一 `EAscendElement`。属性出生时同步到角色的 `Elements` 组件，火攻击、土防御、风攻速、水元素力上限、雷移速沿用统一元素系统。

- 风：扇形风弹，3 轮、每轮 5 颗。
- 雷：玩家周围延迟雷击判定，命中附带 1.2 秒麻痹。
- 水：从起飞点向外扩散的两轮水波，每轮对同一个玩家只命中一次。
- 火：16 次随机落点尝试，间隔 0.35 秒，玩家周围 60～550cm 均匀面积采样；预警 0.8 秒后从上方 1000cm 落下直径 150cm 的球。每颗基础伤害 28，最终结算包含火属性加成。
- 土：沿玩家方向依次推进的 6 段地面冲击，附带击退和挑起。

调参入口是对应龙 DA 的 `Take Off Skill` → `DA_DragonSkill_*`。可配置模式、波数、间隔、预警、散布、球体大小、伤害、硬直、击退、材质，并可替换 `HazardClass` 为派生技能 Actor。当前均为简单几何体，没有粒子特效。

火龙预警与下落阶段共同占用世界级 8 颗预算，多玩家、多火龙共享。达到上限会跳过本次生成，不积攒延迟爆发；落点固定后不追踪玩家。无有效地面或被屋顶堵住的落点会拒绝生成。服务器结算伤害，静态遮挡阻止冲击穿墙，同一颗球不会重复伤害。出生过程预留预算，销毁即释放。

`AM_Dragon_Roar` 暂用现有抬头吐息动画作为龙吼姿态，0.85 秒的 `DragonAction/Roar` Notify 触发：全体存活玩家硬直 0.85 秒并强震屏，有视线且 700cm 内额外击退。复用本项目相机/手柄反馈组件及玩家震屏倍率。遭遇与近距离冷却完成后可吼叫，默认冷却 18 秒。动画和释放时点均可独立替换。

`AM_Dragon_TakeOff` 的 0.72 秒 `TakeOffSkill` Notify 释放该属性技能。Notify 校验 Montage 与实例 ID，重复或旧通知不生效。打断、返巢和死亡清理技能队列及已生成的技能 Actor；普通起飞结束则允许技能波次继续。DA 的 `Cancel On Caster Hit` 可关闭技能的受击取消。

玩家硬直由独立 `AscendCrowdControlComponent` 管理，不借用攻击移动锁。硬直取消当前近战、远程、GAS 能力和闪避位移，清空连招缓存，阻止新攻击/技能/闪避输入；保留物理移动来执行击退。结束或死亡释放硬直，不依赖蒙太奇结束回调解锁。重复硬直取较晚结束时间。

在编译后运行 `SetupDragonElements.py` 创建/更新五种龙配置（会覆盖脚本列出的技能及龙吼参数，不覆盖既有近战/飞行调参）。现有关卡实例转换为火龙，其他四种只创建可放置蓝图，避免自动在关卡堆放敌人。


2026-09-22 五行玩法验证：Development Editor 编译通过；完整 `Ascend.Combat` 18 项中 17 项通过，仅既有 Dummy 在 NullRHI 下的 Niagara 特效断言失败。新增 `ElementalDragonElements` 覆盖全体玩家硬直/范围击退、硬直释放与死亡、五种技能真实 GAS 伤害、预警无伤害、重复命中防护、多火龙共享 8 颗上限、无地面拒绝生成、旧/重复起飞通知、取消和施法者死亡清理。旧龙、飞行、连续受击材质和玩家连招回归均通过。

`VerifyDragonElementsAssets.py` 校验五种蓝图与独立 DA、统一 `DA_Elements`、各元素外观、受击 Rim 参数及血条绑定，结果在 `Saved/DragonElementsAssets.json`。自动 PIE 已观察 IDLE → ALERT → RECOVER → TAKING_OFF → FLYING/AIR_ATTACK → LANDING → RETURN_HOME，记录 900 血量、吼叫硬直、震屏计数、硬直解除、陨石预警及下落；实际同时存在峰值 5 颗。报告 `Saved/DragonElementsPIE.json`，截图 `Saved/Screenshots/WindowsEditor/Dragon_Fire_Meteors.png`。尚未人工手感或多客户端联机验收。
