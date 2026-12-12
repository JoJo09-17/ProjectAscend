#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "FluidNinjaScalarOverride.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendProjectileProfile.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UNiagaraSystem;

USTRUCT(BlueprintType)
struct FAscendArrowSolverCurve
{
 GENERATED_BODY()
 UPROPERTY(EditAnywhere, meta=(GetOptions="FluidNinjaCpp.FluidNinjaCppComponent.GetRuntimeScalarNames")) FName Parameter = TEXT("Divergence");
 UPROPERTY(EditAnywhere) EFluidNinjaScalarMode Mode = EFluidNinjaScalarMode::Multiply;
 /** Time since launch in seconds. Empty multiplier is one. */
 UPROPERTY(EditAnywhere) FRuntimeFloatCurve Flight;
 /** X is normalized dissipation time. Changes relative to its first key are added to the final flight value. */
 UPROPERTY(EditAnywhere) FRuntimeFloatCurve DissipationDelta;
};

/** Projectile body and flight presentation. Attack damage, speed and radius live on the combat profile. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendProjectileProfile : public UDataAsset
{
 GENERATED_BODY()
public:
 UAscendProjectileProfile();
 UPROPERTY(EditAnywhere, Category="Fluid Trail|Wind") TObjectPtr<class UAscendWindMotorProfile> TrailWindProfile;
 /** Emit the configured motor into the world wind field even without a legacy fluid trail. */
 UPROPERTY(EditAnywhere, Category="Fluid Trail|Wind") bool bEmitWorldWind = false;
 UPROPERTY(EditAnywhere, Category="Fluid Trail|Wind") FTransform TrailWindTransform = FTransform(FRotator(80,0,0), FVector(-45,0,0));
 UPROPERTY(EditAnywhere, Category="Fluid Trail|Wind", meta=(ClampMin="0")) float TrailWindStrengthScale = 1.f;
 UPROPERTY(EditAnywhere, Category="Fluid Trail|Solver", meta=(TitleProperty="Parameter")) TArray<FAscendArrowSolverCurve> TrailSolverCurves;
 UPROPERTY(EditAnywhere, Category="Fluid Trail") bool bElementFluidTrail = false;
 UPROPERTY(EditAnywhere, Category="Fluid Trail", meta=(ClampMin="1", Units="cm")) float TrailRadius = 10.f;
 UPROPERTY(EditAnywhere, Category="Fluid Trail", meta=(ClampMin="0.1", Units="s")) float TrailDissipationTime = .8f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Mesh") TObjectPtr<UStaticMesh> Mesh;
 /** Sweep this mesh at projectile scale and render the flight FX only. */
 UPROPERTY(EditAnywhere, Category="Mesh") bool bUseMeshForCollision = false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Mesh") TObjectPtr<UMaterialInterface> MaterialOverride;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Mesh") FTransform MeshTransform;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="FlightFX") TObjectPtr<UNiagaraSystem> FlightNiagara;
 /** Selected elements use a world-space Niagara trail that finishes after impact. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="FlightFX") TMap<EAscendElement, TObjectPtr<UNiagaraSystem>> WorldTrailByElement;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="FlightFX") FTransform FlightFXTransform;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="FlightFX") FName DirectionParameter = TEXT("User.ProjectileDirection");
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="FlightFX") bool bDirectionInLocalSpace = false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight",meta=(ClampMin="0.1")) float LifeSpan = 3.f;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Flight",meta=(ClampMin="0")) float GravityScale = 0.f;
};
