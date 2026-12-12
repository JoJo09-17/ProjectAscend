# 五元素使者

使用 `/Game/ArtAsset/Character/Monster/T2/EarthElemental` 的网格、动画和石质材质。元素类型复用项目的风、雷、水、火、土；没有另外建立枚举或伤害体系。

## 放置和调节

可直接放置的敌人位于 `/Game/Blueprints/AI/Emissaries/BP_Emissary_{Wind,Thunder,Water,Fire,Earth}`。

配置位于 `/Game/Combat/ElementalEmissary/Profiles`：

- `DA_Emissary_*`：元素、感知、移动、近战和施法动作、冷却、瞄准锁定、收招、受击 Montage 与材质控制器。
- `DA_EmissaryAbilities_*`：现有 GAS AbilitySet，初始生命分别为 320、320、350、320、420。
- `DA_EmissaryProjectile_*`：弹体存活时间、重力与 Flight Niagara。五系飞行粒子来自 Projectiles_Spells_VFX_Vol_2 的 Lvl_1，风 15、雷 02、水 08、火 06、土 11。

攻击数组前两项为左右手近战，第三项为 Spell 远程。风发射三枚扇形小球；雷快速三连发；水发射较慢大球；火两连发；土发射缓慢重型大球。它们通过共用伤害计算读取元素倍率，不在 AI 中重复计算。

射速、伤害、碰撞半径在攻击项的 `Shot` 中配置；球体外观在对应 Projectile DA 中配置。改变碰撞半径时同步调整模型缩放。所有弹体使用既有 `AAscendRangedProjectile`，未添加新特效。同一使者的球相互忽略碰撞，也不会遮挡后续瞄准射线。

## 状态与动画

服务端 C++ 状态机：Idle → Alert → Chase / Reposition → MeleeAttack 或 SpellWindup → SpellCast → Recover；另有 HitReact、ReturnHome、Dead。`State` 复制到客户端并提供给动画实例。动画蓝图 `ABP_ElementalEmissary` 以 Speed 驱动待机、走、跑 BlendSpace，通过 `EmissarySlot` 播放动作；不使用人形敌人的行为控制器。

Spell 蒙太奇连续使用 SpellReady、Spell、SpellChannel，段间保持原资源首尾姿态。出手由 `AscendEmissaryNotify` 的 Release 决定；每次连发必须使用不同的 ReleaseIndex。CastStart 表示进入施法阶段，AimLockTime 控制停止跟踪玩家的时刻。近战使用 DamageOpen / DamageClose 和手部骨骼扫掠，同一动作对同一玩家只造成一次伤害。

通知同时验证蒙太奇实例 ID 和动作状态；取消、受击、僵直、死亡后不再生成尚未释放的攻击。已发射弹体按自身生命周期结束。动作序号防止旧动画结束回调解锁新动作；受击使用共用移动锁和受击控制器。每次真实伤害重播一次材质曲线，受击动画另有冷却。

血条使用 `WBP_WorldHealthBar` 绑定实际 ASC，隐藏再显示后自动恢复绑定。模型仅绕 Z 轴旋转 -90°，保持直立；没有腿部 IK。死亡保留资源自带的碎裂动作与最终姿态，不切换布娃娃。

## 验证与维护

- `SetupEmissary.py` 生成资源。它会重写上述预设参数；后续人工调参后不要无条件重跑。
- `VerifyEmissaryAssets.py` 检查五种蓝图、DA、元素绑定、血条、受击材质接口、Montage Slot；采样移动动画根部和躯干的组件空间轨迹、循环首尾与施法拼接点。
- `RunEmissaryChecks.py` 运行 `Ascend.Combat.Enemy.ElementalEmissary`，覆盖五种配置、弹体散射实际移动、旧通知隔离、真实伤害打断、每次伤害重播材质、近战单次伤害、墙体遮挡、返回和死亡清理。
- `VerifyEmissaryPIE.py` 临时放置五种使者，在 PIE 观察各自的警觉、施法前摇、发射、恢复和死亡，完成后删除测试演员并恢复地图。该检查不等于人工操作手感验收或多人联网验收。

编译前使用项目 `Scripts/SaveAndCloseEditor.py` 保存全部并正常关闭，编译后重开编辑器。资源生成和验证通过项目 `Scripts/RunEditorPython.py` 执行。
