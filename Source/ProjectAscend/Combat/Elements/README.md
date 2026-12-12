# 元素与结晶选择

## 亲和力规则

统一元素为 None、Wind、Thunder、Water、Fire、Earth。玩家出生无元素，各项亲和力为 0；敌人由组件 InitialElement 或龙的 DA 指定元素。

亲和力使用 0–100 的百分点。第一次选择某种元素按 `/Game/Combat/Elements/DA_Elements.InitialAffinity` 初始化，当前为 10。重复选择不会叠加或重置；切换保留各元素已获得的数值，但只有当前选择的元素提供战斗加成。HUD 五行始终显示已获得的百分比，并高亮当前元素。

- 火：攻击伤害倍率为 `1 + 亲和力 / 100`，10 对应攻击增加 10%。
- 土：防御倍率为 `1 + 亲和力 / 100`，承受伤害除以该倍率；10 对应防御增加 10%，100 对应防御翻倍。
- 风：基础 AttackSpeed 乘以 `1 + 亲和力 / 100`。
- 水：基础 MaxMana（元素力容量）乘以 `1 + 亲和力 / 100`；100 基础容量在 10 亲和力时为 110。
- 雷：移动速度上限乘以 `1 + 亲和力 / 100`，继续叠加现有冲刺倍率。

风、水通过可移除的 GAS 乘法效果实现，不改写基础值。切换和更改亲和力保留当前元素力绝对值；降低容量仅截断超额部分，不补满元素力。属性依然遵守既有角色/动画速度限制。旧版固定加成参数已替换为此规则。

## DevelopmentMap 结晶

五个蓝图位于 `/Game/Blueprints/Elements/BP_ElementCrystal_{Wind,Thunder,Water,Fire,Earth}`，原生父类为 `AAscendElementCrystal`。材质在 `/Game/Combat/Elements/Crystals`。

DevelopmentMap 出生点附近放置五个结晶，世界位置 X=-260，Y=340/680/1020/1360/1700，Z≈102。World Outliner 文件夹为 `Elements/Selection Crystals`。每个结晶包含带棱面的悬浮晶体、底座、元素名称和交互提示，颜色取自现有元素 UI DA。

接近至默认 220 cm 内且没有墙体遮挡时，最近的结晶显示 `[A] 选择元素`。A 沿用 `IA_Jump` 唯一物理映射，在控制器输入入口优先路由至结晶；附近没有结晶则照常跳跃。交互只在 Started 触发，按住、释放、重复选择不会累加；攻击/闪避/受击/死亡期间拒绝切换。即使因动作状态拒绝，附近结晶也会消费该次 A，避免误跳。

## 接口和资产

- `Elements.GetElement/SetElement` 查询和切换当前元素，None 清除激活状态。
- `Elements.GetAffinity/SetAffinity` 读取或设置某元素的百分点；写入限权威端，拒绝 NaN/Inf，限制到 0–100。
- `Elements.OnElementChanged` 通知选择变化；HUD 直接读取当前玩家组件，可跟随数值和 Pawn 更新。
- `Elements.SetElementProfile` 更换初始化配置；不会重置已经取得的亲和力。
- `SetupElementCrystals.py` 创建蓝图、材质并首次放置五个结晶，重复运行保留现有位置。
- `SetupElementHUD.py` 启用现有 WBP_MainHUD 的亲和力面板，保留已有图标/材质/字体。

## 验证

`python Elements/RunElementChecks.py Ascend.Combat.Elements` 验证比例加成、0/100 边界、重复切换、移动锁/受击/死亡，以及 A 键控制器路由。省略测试过滤器可运行完整战斗回归。

`VerifyElementCrystalsPIE.py` 使用真实 Enhanced Input 的 IA_Jump 注入按下/释放，在 DevelopmentMap 逐个验证五个结晶与 UI；报告为 `Saved/ElementCrystalsPIE.json`，截图为 `Saved/Screenshots/WindowsEditor/ElementCrystals.png`。临时位移、镜头和 AI 调整只存在于 PIE。

本次范围为项目现有本机玩法；存档持久化、联网亲和力同步、成长掉落和元素反应仍待后续实现。自动化不能替代实体手柄的人工手感验收。

2026-09-22：编辑器模块编译通过；完整战斗回归 18/19 通过（两项元素测试通过），唯一失败为既有 Dummy 受击 Niagara 特效在 NullRHI 下的创建断言。
