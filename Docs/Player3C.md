# 玩家镜头与 B 键疾跑

配置：`/Game/Combat/Player/DA_Player3C`，类型 AscendPlayer3CProfile。
玩家 BP 的 Player3C 组件引用此 DA；Saber、Archer、Fighter 共用。可在组件上替换为各角色独立的 DA。

## 输入与移动

- 按下 B 立即沿移动方向闪避，不等待松开。
- 继续按住 B 至 SprintHoldDelay（默认 0.28 秒），且闪避位移结束、左摇杆有输入时进入疾跑。闪避恢复动作以 DodgeToSprintBlendTime（默认 0.12 秒）融入跑步。
- 松开 B 立即恢复普通速度上限，由现有移动加减速处理过渡。松开不会再次闪避。
- 默认 SprintSpeedMultiplier 为 1.5，原本 600 的角色疾跑上限为 900。不会改写角色本身的 MaxWalkSpeed。
- 攻击锁、空中、蹲下、死亡、忽略移动输入时禁止疾跑。攻击结束且继续按住 B 可恢复疾跑。
- 暂停、失去输入焦点、切换键鼠、换角色会清除长按意图。重新按 B 才能继续。
- 动画蓝图中的普通和战斗 BlendSpace 绑定 SaberLocomotionPlayRate；超过 LocomotionReferenceSpeed（600）时按实际速度加快步频。攻击 Montage 攻速不受影响。
- 当前实现沿用项目的本地玩家控制路径；没有新增联网移动预测协议。

## 镜头

- 普通跟随：MovementFollowSpeed=10，MovementMaxLag=120。
- 闪避、攻击位移和技能突进：FastActionFollowSpeed=24，FastActionMaxLag=65；高移速在普通与快速跟随之间过渡。
- 相机组件在移动完成后、SpringArm 更新前采样，使用帧率无关指数插值及弹簧臂子步进。
- 目标构图：TargetWeight=0.28，MaximumTargetOffset=160，CompositionResponse=5。保持固定 yaw/pitch，只平移构图。
- 使用手柄当前目标，Fighter 连续冲拳优先使用技能实际跟踪目标；过滤死亡、超距、跨楼层、隔墙目标。换目标、目标消失、疾跑时平滑回正。
- SprintFOVIncrease=9，FOVResponse=5。以相机原有 FOV 为基准，按实际超出普通跑速的比例拓宽视野。站立、顶墙、攻击不会仅因按住 B 拉远镜头。
- 可分别关闭 bEnableSprint、bEnableAdaptiveFollow、bEnableCombatFraming。

资源维护脚本：`Scripts/SetupPlayer3C.py`。只创建缺失 DA，并给既有三套移动动画图接播放速度，不重新生成重定向动画、攻击或脚部 IK。

自动化：`Ascend.Combat.Player3C.InputCameraSprint`。覆盖即时闪避、长按/松开、重复事件、实际移动速度、三职业攻击锁、步频、焦点/暂停/换角色/死亡清理、目标切换、镜头范围与 30/60/120 FPS FOV 过渡。仍需手柄 PIE 体验最终手感。

## 本轮验证

2026-09-21：ProjectAscendEditor Development 编译成功；Player3C.InputCameraSprint、Archer.Locomotion、Archer.MixedCombo、Saber.MixedCombo、Fighter.RushSkill、Fighter.RushTracking、Melee.ContinuousSweep 共 7 项通过。日志：Saved/Logs/Player3CTests.log。

三套 ABP 编译与保存通过；六个移动 BlendSpace 确认没有额外的轴向自动缩放，避免双重加速；手柄映射唯一性通过。日志：Saved/Logs/Player3CSetup.log、Player3CVerify.log。没有进行真人手柄 PIE 手感验收。
