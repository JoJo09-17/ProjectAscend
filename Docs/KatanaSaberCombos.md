# Saber Katana V02 连招动画

`DA_Saber_Manny` 的四段轻击使用 `/Game/ArtAsset/Animations/Katana_Animations/Animations/Sequence2/02_Attack/02_Version_02/01_Combo_Attack_01` 中的 `AS_Combo_Attack_01_01..04_V02_Seq`；四段重击使用同级 `05_Combo_Attack_05` 中的 `AS_Combo_Attack_05_01..04_V02_Seq`。

源动画经 `IKR_KatanaSource` / `RTG_Katana_Manny` 重定向到项目 Manny，目标序列位于 `/Game/Combat/Melee/Manny/KatanaV02`。处理时保留已有的 root 位移；仅在 root 静止时把 pelvis 水平位移烘焙到 root，并同步双脚 IK 目标。当前 Montage 位于 `/Game/Combat/Melee/Montages/AM_Manny_Saber_KatanaV02_Light01_01..04` 和 `...Heavy_01..04`。

当前只将 DA 的四段轻击 Montage 引用换为 01；四段重击及武器配置保持原值。轻重击仍共用四段连招进度、提前输入缓存、伤害窗口后衔接、移动锁和原有取消规则。逐段伤害、播放倍率、反馈缩放与重击第四段身后闪身参数均保留原 DA 数值。轻击沿用原伤害窗口时点：`0.10–0.37`、`0.13–0.61`、`0.10–0.32`、`0.17–0.57` 秒；重击第四段保留 `0.12` 秒闪身 Notify。旧轻击 Montage 不再被 DA 引用，保留作回退。

武器附件现使用 `/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequin_UE4/Character/Mesh/Katana_sword`，挂在项目 Manny 的 `hand_r`。源包的 `Katana_weapon_01` 骨骼在项目 Manny 中不存在，因此挂载偏移取源动画首帧该骨骼相对右手的变换。新刀模型的长轴为本地 `+Z`；近战伤害盒从刀格沿 `+Z` 扫描 100 cm，与可见刀尖约 105 cm 对齐。`Scripts/ConfigureKatanaSaberWeapon.py` 写入配置，`Scripts/VerifyKatanaSaberWeapon.py` 从磁盘重新读取并验证。

维护脚本：`Scripts/SetupKatanaSaberCombos.py` 创建和配置全部资产；`Scripts/SwitchKatanaSaberLightTo01.py` 只迁移四段轻击；`Scripts/VerifyKatanaSaberCombos.py` 校验 DA 引用、窗口、Root Motion 和多个时点的脚部 IK。此次执行记录在 `Saved/KatanaLight01Switch.json` 与 `Saved/KatanaSaberComboVerification.json`。

2026-09-25 验证：从磁盘重新加载后，八段资产静态校验与 Katana 武器校验通过；双脚 IK 在五个采样时点的最大位置误差 0.846 cm、最大旋转误差 0.447°。`Ascend.Combat.Saber.MixedCombo` 和 `Ascend.Combat.Melee.ContinuousSweep` 自动化测试通过。新动画的实际挥刀接触时机、连招混合、Root Motion 距离和闪避手感仍需 PIE 实机确认。

Root Motion 保留新包的原始前冲：轻击第 3 段约 721 cm（源序列约 731 cm），第 4 段约 808 cm（源序列约 812 cm）。PIE 时应重点检查是否冲过锁定目标；若需要收敛位移，可针对目标序列调 `ScaleAttackRootTranslation`，再复验混合姿态、位移和命中时机。
