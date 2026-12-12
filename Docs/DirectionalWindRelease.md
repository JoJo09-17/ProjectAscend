# 动画定向风渐隐

定向风 Notify 结束后，其身份立即结束，但风源在结束位置保留并逐渐降为零；角色后续走动不会拖走余风。`UAscendWindMotorProfile` 的 `Wind / Lifetime / Notify Release Seconds` 控制时长，默认 0.4 秒，0 表示立即停止。

采用按实际时间计算的 smoothstep lerp，不受帧率影响。渐隐结束销毁临时风源；连招下一段能独立开始，旧 Notify 不会清掉新段。显式 StopAllWind、死亡和取消仍清理风源。骨骼运动源继续使用已有 VelocityReleaseRate 指数衰减。

风场体积没有在动画结束时整体清空。Ninja 输入 RT 的消费后清空属于每步输入协议，保留这一协议，避免把旧输入重复累积。
