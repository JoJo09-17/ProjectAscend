# 受击特效与贴花

默认 DA：`/Game/Combat/ImpactFX/Profiles/DA_EnemyImpact_Default`。
它是 `AscendImpactFXProfile` 类型。可在内容浏览器新建同类型 Data Asset，供不同角色、武器或动画复用。

## 配置资源

- VFX：NiagaraSystem 与 ParticleSystem 均可选，同时填写会同时生成。设置缩放、偏移和最大存活时间。
- 使用 Mesh Socket：启用后填写骨骼或 Socket 名。Attach VFX 控制是否跟随模型；关闭时留在生成位置。
- Decal：填写 Deferred Decal 材质。DecalSize 的 X 是投射深度，Y/Z 是贴花覆盖范围。
- Ground 默认向下检测地面；ImpactSurface 使用本次命中的位置与法线。
- FadeDelay 控制保持时间，FadeDuration 控制消退时间。消退后清理组件，不销毁被击中的角色。

默认粒子与暗红圆形贴花仅为可替换示例。

## Niagara 初始方向

当前 `NS_EnemyImpact_Default` 已添加 Vector 用户参数 `User.ProjectileDirection`。在 Niagara 的初始速度或方向模块中，把方向输入绑定到这个用户参数，再用独立的速度值控制粒子速度。

命中时保存子弹的归一化飞行方向，受击 Notify 延迟触发时仍可读取，即使子弹已经销毁。系统先创建未激活的 Niagara 组件，写入方向后再激活，供 burst 首帧使用。

DA 的 `VFX / Direction` 中可以修改参数名。默认传世界空间方向；如果 Niagara 方向输入使用特效局部空间，启用 `Niagara Direction In Local Space`，会按生成后的组件变换转换方向。近战没有子弹时使用命中方向，普通无受击上下文的 Notify 使用模型朝向。

## 角色默认配置

Niagara 激活前会将受击角色的主骨骼网格传入 `User.Skeletal Mesh Reader`（Skeletal Mesh 数据接口），供首帧采样当前动画姿态；无需开启 Attach VFX。DA 的 `VFX / Skeleton / Niagara Skeletal Mesh Parameter` 可修改参数名，设为 None 可关闭绑定。不含该接口的特效会跳过此步骤。

在 `DA_Saber_Manny` 或 `DA_Archer_Manny` 的 `HitReaction / HitFXProfile` 指定默认 DA。
受击发生时记录本次命中位置与方向，实际生成时间交给动画 Notify。

## 受击材质（MaterialController）

同一个 `HitReaction` 分组下还有 `HitReactionMaterial`，指向一个 MaterialController DA
（默认资产：`/Game/Materials/DA_HitReact_Enemy`）。受击 Montage 真正播放时会在受击者身上
施加这层材质，用 MID 参数做受击闪光，和动画、Niagara、贴花同一拍。

**必须逐档案绑定**：属性留空时运行时静默跳过，不会报错，所以"配了没效果"十有八九是绑到了
别的档案（每个敌人用哪个档案由它的 `MeleeCombat / Profile` 决定）。当前已绑定：
`DA_Saber_Manny`、`DA_Archer_Manny`、`DA_Fighter_Manny`。改动档案后可用
`Scripts/BindEnemyHitReactionMaterial.py` 幂等补齐（只填空的，不覆盖手改），
`Ascend.Combat.Enemy.HitMaterialBinding` 会在绑定缺失时直接失败。

- 打的位置：`AAscendEnemyCharacter::PlayHitReactionMaterial`，在 `MulticastHitReaction`
  里紧接 `Montage_Play` 成功之后调用，所以每台看到受击的机器都会播，Montage 没播起来就
  不会有材质。
- 连续受击是**替换**而不是叠加：同一层先移除再重新施加，所以快速连击是重新开始而不是越叠越亮。
  其他系统施加的层不受影响。
- 死亡时 `HandleDeathStarted` 会清掉这层，尸体不会留着闪光。
- DA 的时间线与受击 Montage 各管各的：`Duration` 是这层材质自己的时间轴（默认 0.3 秒一次
  衰减到 0），Montage 多长都不影响它。想跟 Montage 对齐就改 DA 的 `Duration`。
- 默认 DA 只驱动 Rim 三个参数（`RimColor` 曲线 1→0、`RimIntensity` 曲线 6→0、
  `RimExponentIn` 常量 3）。Manny 贴身材质本来就有这三个参数，所以不用改材质即可生效；
  换成别的骨架时，把 DA 的曲线/常量改到该材质暴露的参数上，或补 `Parameters|Custom` 条目。
- 留空 `HitReactionMaterial` 就是纯动画 + 特效的受击，行为与之前完全一致。

`Scripts/SetupEnemyHitReactionMaterial.py` 幂等创建该 DA（已存在时默认不动，改 `RESET` 才重写）；
`Scripts/BindEnemyHitReactionMaterial.py` 幂等把 DA 绑到敌人档案的 `HitReactionMaterial` 上。

调色提醒：曲线的 X 轴是**秒**，所以 0.3 秒的效果其键应落在 0~0.3。若把颜色曲线的 X 轴拉到
0~5.76 这类远超 `Duration` 的范围，实际只会播到曲线开头那一小段，看起来就像"没效果/效果不对"。

回归：`Ascend.Combat.Enemy.HitReaction` 覆盖受击起材质、曲线/常量到达 MID、连击只保留一层、
清除后参数回到基线、死亡清材质；`Ascend.Combat.Enemy.HitMaterialBinding` 用**真实敌人档案**
驱动一次伤害，验证绑定存在且参数确实到达网格（绑定漏了或挂错档案会在这里失败）；
`Ascend.Materials.*` 覆盖材质系统本身。两个测试的期望值都从 DA 现算，方便你随时调颜色和曲线。

## 动画时点

打开 `/Game/Combat/HitReaction/Montages` 中的受击 Montage，在 `ImpactFX` 通知轨道添加 `Ascend Impact FX`。

- Spawn VFX、Spawn Decal：可同时启用，或用两个 Notify 分别控制。
- Profile：指定时覆盖角色 DA；留空则使用角色的 HitFXProfile。
- Use Hit Reaction Context：敌人受击默认启用。关闭后可将该 Notify 用于其他动画，但必须指定 Profile；位置使用模型位置或 DA 中的 Socket。

当前示例在 0.06 秒生成 VFX，在 0.12 秒生成贴花。拖动两个 Notify 即可修改时间，无需修改 C++。
重播受击动画时记录新的命中；同一受击实例的每类效果最多生成一次。被打断、已经结束或死亡后的受击 Notify 不会补生成效果。

## 脚本

`Scripts/SetupImpactFX.py` 创建默认示例，并重设八个受击 Montage 的时点为 0.06 / 0.12 秒。
重复运行会保留已有 DA 与材质配置，但会重设 Notify 时间，因此手工调好时点后无需重跑该脚本。
