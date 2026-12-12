# 玩家与敌人配置

玩家职业和怪物使用不同的配置类型与编辑入口。共享父类只保留能力、战斗、元素、反馈和移动等通用字段。

## 玩家

玩家蓝图的 Class Defaults → Player Setup → Player Profile，只能选择 `UAscendPlayerCharacterProfile`：

- `/Game/Characters/Players/Configuration/DA_Player_Saber`
- `/Game/Characters/Players/Configuration/DA_Player_Archer`
- `/Game/Characters/Players/Configuration/DA_Player_Fighter`

对应玩家蓝图是 `/Game/Blueprints/BP_AscendSaber`、`BP_AscendArcher`、`BP_AscendFighter`。基础 `BP_AscendPlayerCharacter` 保留为兼容入口，默认使用玩家 Saber 配置。

玩家配置包含职业战斗 DA、输入、3C、镜头等参数，不含 Dragon Profile、Emissary Profile。Combat Profile 的选择器排除这两种怪物专属 DA，运行时也拒绝这种误配。

DevelopmentMap 使用地图中已放置的 `BP_AscendPlayerCharacter` 作为实际主角：`Auto Possess Player = Player 0`，`Is Spatially Loaded = false`。切职业直接修改这个实例的 `Player Setup → Player Profile`，保存后重新开始游戏即可。当前选择 Fighter。常驻加载保证角色在开局接管玩家，不会先生成另一个默认职业。

只有没有预放置玩家的关卡才使用 GameMode 的 Default Pawn Class 作为出生回退；DevelopmentMap 不需要同步修改它。

## 敌人

敌人蓝图的 Class Defaults → Enemy Setup → Enemy Profile，只能选择 `UAscendEnemyCharacterProfile`，位于 `/Game/Characters/Enemies/Configuration`。龙和元素使者的专属引用仅存在于敌人配置，敌人不包含输入、3C 或玩家镜头参数。

`/Game/Blueprints/AI/BP_Saber` 和 `AI/BP_Archer` 是原有近战与远程敌人，不是玩家职业蓝图。Dummy、龙、元素使者均保持敌人身份与原有 AI 实现。

## 应用与迁移

配置在构造和组件初始化之前应用；`Apply Character Profile` 可以在编辑器预览，开始游戏后拒绝重新应用。已绑定配置时，组件上的字段是配置结果，独立调参应进入对应 Player Profile / Enemy Profile 引用的 DA。

旧 `Character Profile` 字段不再作为可编辑入口。具体角色成功应用新配置后会清除旧序列化引用。`/Game/Characters/Configuration` 的旧资产保留作历史参考，不再作为当前角色的配置入口。

`MigrateCharacterRoles.py` 从 `Saved/CharacterRoleSplitBefore.json` 快照迁移原有参数和引用；这是一次性迁移，不应在后续手工调参后重跑。`VerifyCharacterRoles.py` 校验角色类型边界、已保存数值和蓝图绑定。旧 `MigrateCharacterConfig.py` 已停用，避免恢复混合配置。

元素/能量依然共用一个 Elements 组件与同一 GAS 能量值；本次不改变战斗组件、动画 Notify、伤害执行或敌人技能算法。

## 本次验证（2026-09-27）

17 份旧配置迁移后的 420 个有效字段与快照一致，19 个蓝图和 1 个已放置角色完成绑定验证。Development Editor 编译成功；配置类型隔离、Saber/Archer 混合连招、Fighter 技能、龙战斗/元素/飞行、元素使者及基础元素共 9 项自动化测试通过。实际 PIE 确认被玩家控制的是 `BP_AscendFighter`，使用 `DA_Player_Fighter → DA_Fighter_Manny`。本轮没有进行实体手柄手感验收。

报告：`Saved/CharacterRoleSplitVerification.json`、`Saved/CharacterRoleSplitPIE.json`；回归日志：`Saved/Logs/CharacterRoleTests.log`。


2026-09-27 补充：实际 PIE 验证了被控制对象与场景实例同名、游戏世界只有一个玩家角色、配置为 `DA_Player_Fighter → DA_Fighter_Manny`。验证脚本现在优先检查已设置 Player 0 的场景角色。
