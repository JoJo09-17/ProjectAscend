#include "Combat/AscendMeleeProfile.h"

int32 UAscendMeleeProfile::GetRangedStageCount(bool bHeavy) const
{
	const auto& Stages = bHeavy ? RangedHeavyStages : RangedLightStages;
	if (!Stages.IsEmpty()) { return Stages.Num(); }
	return bHeavy ? (RangedHeavyMontage ? 1 : 0) : RangedLightMontages.Num();
}

FAscendRangedComboStage UAscendMeleeProfile::GetRangedStage(bool bHeavy, int32 Index) const
{
	FAscendRangedComboStage Result;
	const int32 Count = GetRangedStageCount(bHeavy);
	if (Count <= 0 || Index < 0) { return Result; }
	const auto& Stages = bHeavy ? RangedHeavyStages : RangedLightStages;
	if (!Stages.IsEmpty()) { return Stages[Index % Count]; }
	Result.Montage = bHeavy ? RangedHeavyMontage : RangedLightMontages[Index % Count];
	return Result;
}
