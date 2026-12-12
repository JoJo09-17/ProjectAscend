#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NiagaraDataInterfaceExport.h"
#include "AscendSceneFluidActor.generated.h"
class UFluidNinjaCppComponent;
class UStaticMeshComponent;
class UAscendEnvironmentProfile;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UNiagaraComponent;

struct FAscendSceneFluidSample
{
 FVector Position = FVector::ZeroVector;
 FVector Velocity = FVector(0,0,120);
 float Radius = 60.f;
 float Density = 1.f;
};

/** Transient world-owned canvas. Never discovers, binds or restyles a character canvas. */
UCLASS(Blueprintable, BlueprintType)
class PROJECTASCEND_API AAscendSceneFluidActor : public AActor, public INiagaraParticleCallbackHandler
{
 GENERATED_BODY()
public:
 AAscendSceneFluidActor();
 /** Native compatibility only. Authored scene BPs disable this to own their presentation defaults. */
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Scene FX") bool bUseProfilePresentationSettings = true;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> TraceMesh;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UFluidNinjaCppComponent> Ninja;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient) TObjectPtr<UTextureRenderTarget2D> Input;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraComponent> Particles;
 UFUNCTION(BlueprintPure, Category="Scene FX") int32 GetParticleInputCount() const { return ParticleSamples.Num(); }
 UFUNCTION(BlueprintPure, Category="Scene FX") TArray<FVector> GetParticleInputPositions() const;
 virtual void ReceiveParticleData_Implementation(const TArray<FBasicParticleData>& Data, UNiagaraSystem* System, const FVector& SimulationPositionOffset) override;
 virtual void Tick(float DeltaSeconds) override;
 bool Configure(const UAscendEnvironmentProfile* Profile, bool Smoke);
 TArray<FAscendSceneFluidSample> Samples;
protected:
 virtual void BeginPlay() override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
 UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> SourceMaterials;
 UPROPERTY(Transient) TObjectPtr<const UAscendEnvironmentProfile> Profile;
 TArray<FAscendSceneFluidSample> ParticleSamples;
 double LastParticleTime = -1;
 uint32 SourceCursor = 0;
 bool AcceptParticles = true;
 void Collect(float DeltaTime);
};
