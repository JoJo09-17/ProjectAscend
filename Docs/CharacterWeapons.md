# 职业武器配置

打开 `/Game/Combat/Melee/Profiles/DA_Saber_Manny` 或 `DA_Archer_Manny`，在 Weapon 分类下编辑 `WeaponAttachments`。每项可配置 StaticMesh 或 SkeletalMesh、骨骼/Socket 名称 Bone 和相对变换 Offset，模型默认保留自带材质。运行时按角色所引用的 DA 装备，主角与敌人共用。

Saber 使用 Sword_Animations 包自带的 Sword。其原始武器骨骼 weapon_r1 的姿态转换为项目 hand_r 的偏移。第一项武器同时作为近战轨迹来源。该剑的刀刃沿模型 +Y 方向，配置 BladeRotation 的 Yaw=90、BladeBaseOffset=(0,12,0)、BladeLength=156 cm，伤害窗口仍由 Montage Notify 控制。更换其他剑时同步调整这三个参数，使碰撞盒和刀光跟随真实刀刃。

Archer 使用资源包自带的骨骼 Bow 和静态 Holder_Arrow 箭袋，挂在 hand_l 和 spine_03。偏移从原动画的 Weapon_Bow_L、Arrow_Holder_01 骨骼读取。当前仅装备弓模型，尚未接入弓弦拉伸动画。射出的箭矢仍由各攻击的 ProjectileProfile 管理，保持已有子弹特效配置。

`SetupPackWeapons.py` 用于首次配置，不要在手调偏移后重跑，否则会恢复本次默认配置。

2026-09-14：项目 Editor 模块编译通过。`Ascend.Combat` 回归通过，覆盖实际生成资源剑、左手骨骼弓和躯干箭袋组件，剑的长轴和刀刃中心与碰撞轨迹一致，以及原有四段连招、取消和敌人受击。日志：`Saved/Logs/PackWeaponsCombatTests.log`。挂点视觉效果仍需在 PIE 中确认。
