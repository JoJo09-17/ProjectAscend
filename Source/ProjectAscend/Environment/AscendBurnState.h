#pragma once
#include "CoreMinimal.h"
#include "Environment/AscendEnvironmentProfile.h"
#include "AscendBurnState.generated.h"

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendBurnState
{
 GENERATED_BODY()
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float Heat = 0.f;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float Fuel = 1.f;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float Wetness = 0.f;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool Burning = false;
 float Char() const { return 1.f - Fuel; }
 void AddHeat(float Amount) { if (FMath::IsFinite(Amount)) Heat = FMath::Clamp(Heat + FMath::Max(0.f, Amount), 0.f, 10.f); }
 void AddWater(float Amount)
 {
  if (!FMath::IsFinite(Amount) || Amount <= 0.f) return;
  Wetness = FMath::Clamp(Wetness + Amount, 0.f, 1.f);
  Heat = FMath::Max(0.f, Heat - Amount * 4.f);
  if (Wetness >= .5f || Heat <= 0.f) Burning = false;
 }
 void Advance(float Dt, const UAscendEnvironmentProfile& P)
 {
  if (!FMath::IsFinite(Dt) || Dt <= 0.f) return;
  Wetness = FMath::Max(0.f, Wetness - FMath::Max(0.f, P.DryingPerSecond) * Dt);
  if (Fuel <= 0.f || Wetness >= .5f) Burning = false;
  else if (Heat >= FMath::Max(.01f, P.IgnitionHeat) * (1.f + Wetness * 2.f)) Burning = true;
  if (Burning)
  {
   Fuel = FMath::Max(0.f, Fuel - Dt / FMath::Max(.1f, P.FuelSeconds));
   Heat = FMath::Max(.01f, P.IgnitionHeat);
   if (Fuel <= 0.f) Burning = false;
  }
  else Heat = FMath::Max(0.f, Heat - FMath::Max(0.f, P.CoolingPerSecond) * Dt);
 }
};
