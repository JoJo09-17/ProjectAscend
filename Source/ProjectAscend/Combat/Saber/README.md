# Saber RT 旋转技能

配置入口：角色 Character Profile → Combat Profile → Saber / Skills → Saber Skill1。
独立技能 DA：`/Game/Combat/Saber/Skills/Spin/DA_Saber_Spin`。

四段依次为 Katana V02 的 Attack Up Floor To Air 02、Air to Floor 03 Start、Loop、End。起手完整表现腾空上挑，第三段在空中循环同一个 Montage 实例；停止输入后保持旋转姿态下降，落地后进入第四段收招。全程共享同一个能力和移动锁，不经过 Idle。

起手和进入段 Montage 上的 Skill Transition Notify 分别位于 1.10 秒和 0.12 秒，采用原生 Branching Point，保证长帧跨越短动画结尾时仍能接入下一段。调整衔接时同步 DA 的 Combo Transition Time 与该 Notify；`SetupSaberSpin.py` 会统一写入。

RT 使用当前 InputTag.Ability.Slot3 映射。X 必须连续触发按下（默认两次、间隔不超过 0.35 秒），起手期间允许提前输入；按住 X 或只按一次不能持续循环。停止连按、资源不足或达到 DA 时长上限时，等当前伤害窗口结束后恢复重力，下降期间关闭旋转伤害，落地进入 End。Y 和重复 RT 不会插入普通连招；取消、受击和死亡清除技能拥有的悬空状态。现有闪避输入可取消技能，但项目的地面闪避不会因此变成空中冲刺。

本版沿用 Fighter 的命中消耗：循环段每个旋转伤害窗口首次命中扣 5 点元素力，同轮多目标不重复扣，挥空不扣。数值在技能 DA 的 Rush Energy Cost Per Punch 中调整（沿用旧字段以兼容 Fighter）。默认关闭 Fighter 的追敌位移。

旋转附加范围判定位于角色中心下方 180 cm，半尺寸为 (320,320,320) cm，可覆盖腾空约 3.8 m 时的地面目标。最后一击半尺寸为 (450,450,160) cm。两者与武器共用每个 Notify 窗口的命中集合，避免多目标、多组件或刀刃重复扣能量、重复伤害；范围判定遵守墙体遮挡。开启 `ascend.Combat.Debug 1` 可查看紫色旋转和橙色收招判定盒。

`Area / Pull` 配置旋转阶段的地面聚拢：默认水平范围 600 cm，垂直覆盖 650 cm，最大牵引速度 450 cm/s，加速度 4000 cm/s²，距中心 100 cm 停止继续吸入。通过 CharacterMovement 的碰撞扫掠积分外部牵引，避免受击 Montage 的 Root Motion 抵消聚拢；保留重力和碰撞，检查敌我、存活和遮挡。停止连按后的下落阶段停止聚拢。最后一击命中施加 900 cm/s 向外、240 cm/s 向上的击退与 0.4 秒硬直。

旋转的 `SpinWind` 保持 `DA_Saber_Spin_Inward`（Omni，强度 -3500，半径 700 cm）。最后一击改用 Montage 上通用的 **Directional Wind** Notify：0.02–0.18 秒，世界方向 `(0,0,-1)`，偏移 `(0,0,100)`，引用 `/Game/Combat/Wind/DA_DirectionalWind_Downward`（Directional / Box，强度 12000，半尺寸 350/220/220 cm）。旧 `FinisherWind` 引用清空，避免向外径向风叠加。配置方法见 `../DirectionalWind.md`。此修改只改变风场方向，伤害和敌人击退保持独立。

四个动画重定向到 Manny。重定向器会将起手的 root 轨迹转入 pelvis，所以起手专门还原源动画 root 轨迹并补偿子骨骼，保留原组件空间姿态；脚部 IK 以 240 Hz 同步。DA 的 Use Airborne Root Motion 开启起手垂直 Root Motion 和循环悬空；Fighter 默认关闭。胶囊执行带碰撞的飞行移动，退出切换 Falling 以寻找实际地面，循环无累计位移。

自动化：`Ascend.Combat.Saber.SpinSkill`；资源检查：`VerifySaberSpinAssets.py`；实际游戏输入/循环/收招检查：`VerifySaberSpinPIE.py`。报告位于项目 Saved。输入验证期间不截图，避免同步截图卡顿超过连按间隔，干扰输入节奏。

范围与风场检查：`VerifySaberAreaPIE.py` 使用 PIE 木桩验证腾空伤害、聚拢、击退和风源启停，报告为 `Saved/SaberAreaPIE.json`。2026-09-26 实测通过：木桩距角色从 400 cm 收拢到约 100 cm，旋转期间造成 160 点伤害，元素力从 100 降到 50，最后一击水平向外速度 900 cm/s，两个方向的风源均按阶段启用并在结束后关闭。Saber 三项专项通过；共享战斗回归保持 23/24，通过项包括能量、Fighter、碰撞和 Player3C，已有 Dummy 的 NullRHI 特效断言失败。

2026-09-26 腾空修正验证：模块编译成功，Saber 三项测试全部通过（移动、普通连招、旋转技能）；同轮共享战斗回归中 Fighter、Player3C、元素和敌人逻辑通过，已有 Dummy 的 NullRHI 受击特效断言仍失败。资源检查确认 root 上升轨迹及 pelvis 相对位置，脚部 IK 最大误差约 0.23 cm。PIE 完整经过起手、进入、循环、落地收招、结束，实测胶囊上升 378.32 cm，维持旋转时垂直漂移为 0 cm，挥空元素力保持 100，停止后落回地面。取消和耗尽资源恢复重力由专项测试覆盖。PIE 使用脚本触发输入，仍需人工手柄确认操作手感；此前自动截图取到编辑器视口，不作为游戏画面验收。
