#pragma once
#include "CoreMinimal.h"
#include "AscendCompositionTypes.h"

struct ASCENDCOMPOSITION_API FAscendCompositionContext
{
    FBox LocalBounds = FBox(FVector(-300,-300,0), FVector(300,300,300));
    // Returns ground height in composition-local coordinates; false means no usable ground.
    TFunction<bool(const FVector2D&, float&)> GroundHeight;
    // true means obstructed by existing scene geometry (excluding the floor contact).
    TFunction<bool(const FAscendCompositionItem&)> IsBlocked;
};

class ASCENDCOMPOSITION_API FAscendCompositionGenerator
{
public:
    static FAscendCompositionRecord Generate(const UAscendCompositionPreset& Preset, int32 Seed, float Naturalness, bool bUseRules, const FAscendCompositionContext& Context);
    static bool ResolveProp(const UAscendCompositionProp& Prop, FAscendCompositionItem& Out, FString& Error);
    static bool Overlap(const FAscendCompositionItem& A, const FAscendCompositionItem& B, float Gap = 0.f);
    static bool InsideRange(const FAscendCompositionItem& Item, const FBox& Bounds);
    static bool SupportedBy(const FAscendCompositionItem& Child, const FAscendCompositionItem& Parent);
    static FBox ItemBounds(const FAscendCompositionItem& Item);
    // Preserves parent transforms; tries leaf items only and rejects invalid candidates.
    static int32 Randomize(FAscendCompositionRecord& Record, int32 Seed, const FAscendCompositionContext& Context);
};
