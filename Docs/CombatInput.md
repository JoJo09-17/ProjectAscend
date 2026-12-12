# 战斗输入映射

输入资源通过 `Scripts/SetupCombatInput.py` 生成、`Scripts/VerifyCombatInput.py` 只读校验，映射上下文是 `/Game/Input/IMC_Default`，动作资源在 `/Game/Input/Actions/`。

## 键位表

| 动作 | 键盘鼠标 | 手柄 |
|---|---|---|
| 轻攻击 | 鼠标左键 | **X（`Gamepad_FaceButton_Left`）**，LB 保留为备用键 |
| 重攻击 | 鼠标右键 | **Y（`Gamepad_FaceButton_Top`）** |
| 闪避 | — | B（`Gamepad_FaceButton_Right`） |
| 跳跃 | Space | A（`Gamepad_FaceButton_Bottom`） |
| 技能 1 | Q | **RB（`Gamepad_RightShoulder`）** |
| 技能 2 | E | **暂未绑定**（两个扳机让给了吸收与技能3） |
| 技能 3 | R | 右扳机（`Gamepad_RightTriggerAxis`） |
| 吸收元素能量 | — | **按住 LT（`Gamepad_LeftTriggerAxis`）** |
| 移动 | WASD | 左摇杆（`Gamepad_Left2D`） |
| 切换目标 | — | 右摇杆（`Gamepad_Right2D`） |

Fighter 已通过 `DA_Fighter_Manny → Fighter Skill1` 配置首个连续冲拳技能，使用技能槽 3 的 RT / R 输入；Seq3 中连续按 X 维持，停止输入接 Seq4，详见 `Docs/FighterRushSkill.md`。其他职业的空技能槽仍不会产生动作。键盘上的 Q/E/R 走 `IA_AbilitySlot_1/2/3`，与手柄的技能键使用同一组输入 Tag。

**LT 现在的职责是按住吸取范围内的元素能量球**（`IA_GamepadAbsorbEnergy`），详见 `Docs/ElementalEnergy.md`；技能 3 因此挪到 RT，技能 2 的键位空着。之后要恢复技能 2 只需在 `GAMEPAD_OWNERS` 里给它指定一个空闲键。

## 一个手柄键只属于一个动作

`SetupCombatInput.py` 里的 `GAMEPAD_OWNERS` 是唯一的归属表（动作 → 它拥有的手柄键，可以多个）。脚本先删掉该动作的其它手柄绑定、以及被别的动作占用的同键，再写入归属表里的键。因此改键只需改归属表并重跑脚本，不会留下"一个键触发两个动作"的旧绑定；`VerifyCombatInput.py` 会断言手柄键互斥。

面键与扳机的值类型由归属键决定：含扳机轴的动作配成 `AXIS1D + InputTriggerDown`（按下即触发），纯面键/肩键配成 `BOOLEAN` 且清空触发器。

## 变更记录

2026-09-19（二）：
- **吸收元素能量由 RT 改到 LT**（`IA_GamepadAbsorbEnergy` = `Gamepad_LeftTriggerAxis`）；LT 原来的技能 3 挪到 RT（`IA_GamepadSkill3` = `Gamepad_RightTriggerAxis`），两个扳机对调，功能没有丢。技能 2 仍然空键。

2026-09-19：
- 新增 **RT = 吸收元素能量**（`IA_GamepadAbsorbEnergy`，按住生效），技能 2（`IA_GamepadSkill2`）解除键位绑定；`GAMEPAD_OWNERS` 里技能 2 的键位写成空元组，校验脚本改为断言 RT 属于吸收动作。

2026-09-18：
- 轻攻击新增手柄 **X**（`Gamepad_FaceButton_Left`），LB 保留为备用；鼠标左键不变。
- 重攻击由右扳机改到 **Y**（`Gamepad_FaceButton_Top`）。
- 技能 1 由 X 改到 **RB**（`Gamepad_RightShoulder`）；技能 2 接管重击腾出的右扳机。
- 改键后 `IA_GamepadLightAttack` / `IA_GamepadHeavyAttack` 为 `BOOLEAN`，`IA_GamepadSkill2` 为 `AXIS1D + InputTriggerDown`，均由校验脚本断言。

## 校验

```powershell
python Scripts/RunEditorPython.py Scripts/VerifyCombatInput.py
```

输出应包含 13 条 `INPUT_VERIFIED` 与结尾的 `COMBAT_INPUT_VERIFIED: attack buttons X/Y, gamepad keys exclusive`。


## B / Sprint (2026-09-21)

B remains exclusively mapped to IA_GamepadDodge. Press starts dodge immediately; continue holding to sprint after the configured delay and dodge movement ends. Release stops sprint intent without triggering another dodge. Settings and camera behavior: [Player3C.md](Player3C.md).
