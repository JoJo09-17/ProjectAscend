# Saber 技能配置

角色的 Combat Profile 使用 `/Game/Combat/Melee/Profiles/DA_Saber_Manny`。

- RT：技能 1，`SaberSkill1` → `DA_Saber_Spin`。冷却 5 秒，原有旋转命中耗能与连按规则保留。
- LB：技能 2，`SaberSkill2` → `/Game/Combat/Saber/Skills/Iaido/DA_Saber_Iaido`。成功施放消耗 20 点元素值，冷却 5 秒，基础伤害 60。
- RB：大招，`SaberUltimate` → `/Game/Combat/Saber/Skills/Power/DA_Saber_Power`。成功施放消耗 100 点元素值，冷却 10 秒，基础伤害 150。

技能冷却独立，从 Montage 成功起播时开始；取消、受击和死亡不返还已经消耗的元素值或重置冷却。元素值不足、冷却中、受击/死亡、空中或另一个技能正在执行时拒绝施放。拒绝请求不会中断正在进行的普通攻击。技能可以打断轻击，不能打断重击，闪避取消按各技能 DA 的 `Allow Dodge Cancel` 设置执行。

居合斩使用 `01_Version_01/02_Combo_Attack_02/AS_Combo_Attack_02_04_Seq`，优先选择锁定敌人；没有锁定时，选择前方 80°、1200 cm 内的可达敌人。施放前和闪现 Notify 都检查目标、遮挡、胶囊路径及敌后可站立落点。闪现后面向敌人，刀刃与角色前方伤害盒共享去重列表。没有目标或落点无效时不扣费、不进入冷却；起播后目标丢失则取消动作，保留已经支付的费用与冷却。

居合闪现位于动画第 0.10 秒，伤害窗口为 0.12–0.23 秒。源动作近 6 米的平移已转换为原地姿态，位移由敌后闪现负责。脚部 IK 在转换后同步。大招使用 `01_Version_01/17_Power_Attack/AS_Power_Attack_Seq`，保留源动画的腾空与穿梭，胶囊通过带碰撞的 Root Motion 移动；结束/取消恢复重力。伤害窗口为 1.12–2.00 秒，同一目标在该窗口只命中一次。

居合使用 240 Hz 的脚部 IK 烘焙。大招高速翻转在 240 Hz 的整键上虽然完全同步，子帧插值仍产生最大约 4.79 cm 偏差，因此仅将大招动画加密到 720 Hz 并重新同步 IK。`RefineSaberPowerFootIK.py` 保留原有辅助骨骼结构和源 Root Motion，同时同步动画模型与运行时采样率；`SetupSaberIaidoPower.py` 已集成该处理。修复验证覆盖 7506 个整键、半键及错位采样点，最大脚部 IK 误差为 **0.563 cm / 0.248°**；原 240 Hz 键上的可见骨骼位置变化小于 0.001 cm，子帧可见姿态变化最大为 0.040 cm / 0.305°。普通轻重击与武器配置通过前后签名检查保持不变。

三个输入标签分别为：RT `InputTag.Ability.Slot3`，LB `Slot2`，RB `Slot1`。LB 的旧轻击映射已移到技能动作；X 继续轻击。`GetMeleeSkillCooldownRemaining(1/2/3)` 对应上述技能编号，提供剩余冷却读取入口。

维护脚本：`SetupSaberIaidoPower.py` 创建、保存两套独立资产并配置输入，`VerifySaberIaidoPowerAssets.py` 检查 DA、Notify、位移和脚部 IK。自动化入口 `Ascend.Combat.Saber.SkillSlots`，覆盖按钮路由、消费与冷却、瞬移/命中时序、失败请求、取消、受击和死亡。`Ascend.Combat.Saber.SpinSkill` 保留技能 1 的连按与落地检查。

## 验证记录（2026-09-27）

- `ProjectAscendEditor Win64 Development -Module=ProjectAscend` 编译通过。
- `Saved/SaberIaidoPowerAssetsVerification.json`：资产、输入、Notify、原始位移与脚部 IK 检查通过。
- `Saved/Logs/SaberHUDRegression.log`：10 项战斗回归与 3 项 HUD 回归全部通过，包括 Saber SkillSlots、MixedCombo、SpinSkill、Locomotion，Fighter Profile/RushSkill/RushTracking，ContinuousSweep、Player3C 和 Enemy HitReaction。
- `VerifySaberIaidoPowerPIE.py` 已准备；本轮因编辑器已有 PIE 在运行，在启动前停止验证，未打断现有试玩。两个新技能的独立场景施放验收及真实手柄手感仍需确认。
