#pragma once
#include "CoreMinimal.h"
#include "FluidNinjaOriginalActorParameters.h"
#include "FluidNinjaCppActor.generated.h"
class UFluidNinjaCppComponent;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialBillboardComponent;
class UBoxComponent;
class USkeletalMeshComponent;
class UTextureRenderTarget2D;

UCLASS(BlueprintType, Blueprintable)
class FLUIDNINJACPP_API AFluidNinjaCppActor : public AFluidNinjaOriginalActorParameters
{
    GENERATED_BODY()
public:
    AFluidNinjaCppActor();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") USceneComponent* Root;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") UStaticMeshComponent* TraceMesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") UMaterialBillboardComponent* EditorIcon;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") UBoxComponent* ActivationVolume;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") UBoxComponent* InteractionVolume;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") UFluidNinjaCppComponent* NinjaLiveComponent;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaTime) override;
    void GatherSimulationInputs();
    void ApplyInteractionCollisionResponses();
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    void ApplyContainerSettings();
    void CaptureInitialOverlaps();
    TMap<int32, FVector2D> UserTrackHistory;
    TMap<FString, int32> OverlapTrackIds;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> InitialNonEventOverlaps;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> OrderedOverlapComponents;
    TSet<TWeakObjectPtr<USkeletalMeshComponent>> SkeletalTracksClearedByReplay;
    TWeakObjectPtr<UPrimitiveComponent> BoundInteractionVolume;
    UFUNCTION() void BeginInteractionOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool FromSweep, const FHitResult& Sweep);
    UFUNCTION() void EndInteractionOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex);
    bool InitialOverlapQueried = false;
    bool InitialOverlapPending = false;
    UFUNCTION() void CompleteInitialOverlapQuery(int32 Linkage);
    int32 NextOverlapTrackId = 100;
    UFUNCTION() void UpdateProximity(int32 Linkage);
    UFUNCTION() void ConfigureInteractionCollision(int32 Linkage);
};
