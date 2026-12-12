#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendEnvironmentProfile.generated.h"
class UFluidNinjaPresetAsset;
class UMaterialInterface;
class UNiagaraSystem;
class AAscendSceneFluidActor;

/** Shared tuning for world combustion and independent scene-owned fluid effects. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendEnvironmentProfile : public UDataAsset
{
 GENERATED_BODY()
public:
 UAscendEnvironmentProfile();
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="25")) float CellSize = 100.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="0.02")) float StepSeconds = .1f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="0.1")) float FuelSeconds = 12.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="0.01")) float IgnitionHeat = 1.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="0")) float CoolingPerSecond = .15f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="0")) float DryingPerSecond = .025f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn", meta=(ClampMin="0")) float SpreadHeatPerSecond = .65f;
 /** Opt in to propagation beyond the attack footprint. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn") bool bEnableFireSpread = false;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Burn") FVector GameplayWind = FVector::ZeroVector;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta=(ClampMin="0")) float FireHeatPerSecond = 4.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Interaction", meta=(ClampMin="0")) float WaterPerSecond = 2.f;
 /** Material combustion remains active when scene Ninja fire/smoke canvases are disabled. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") bool bEnableNinjaPresentation = false;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="1", ClampMax="16")) int32 MaxCanvases = 6;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="1", ClampMax="512")) int32 MaxSources = 256;
 /** Authored BP classes own Ninja, mesh and effect defaults for spawned scene instances. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") TSoftClassPtr<AAscendSceneFluidActor> FireActorClass;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") TSoftClassPtr<AAscendSceneFluidActor> SmokeActorClass;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="100")) float PatchSize = 800.f;
 /** Lift only the fire display plane above grass; fuel and particle source positions stay at their roots. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="0", ClampMax="500", Units="cm")) float FireCanvasHeightOffset = 100.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="0")) float MaxEffectDistance = 6000.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="0")) float TailSeconds = 3.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX", meta=(ClampMin="64", ClampMax="512")) int32 Resolution = 128;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") TSoftObjectPtr<UFluidNinjaPresetAsset> FirePreset;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") TSoftObjectPtr<UMaterialInterface> FireMaterial;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") TSoftObjectPtr<UFluidNinjaPresetAsset> SmokePreset;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene FX") TSoftObjectPtr<UMaterialInterface> SmokeMaterial;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Particles") TSoftObjectPtr<UNiagaraSystem> ParticleSystem;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Particles", meta=(ClampMin="1", ClampMax="64")) int32 MaxParticlesPerCanvas = 64;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Particles", meta=(ClampMin="0", ClampMax="120")) float ParticleRatePerSource = 8.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Particles", meta=(ClampMin="0.05", ClampMax="2")) float ParticleLifetime = .45f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Particles", meta=(ClampMin="1", ClampMax="80")) float ParticleRadius = 16.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Particles", meta=(ClampMin="0", ClampMax="2")) float ParticleDensity = .35f;
};
