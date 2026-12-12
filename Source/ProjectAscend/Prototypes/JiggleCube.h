#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JiggleCube.generated.h"

class UBoxComponent;
class UNiagaraComponent;
class UPhysicsHandleComponent;
class UTextureRenderTarget2D;

UCLASS()
class PROJECTASCEND_API AJiggleCube : public AActor
{
    GENERATED_BODY()
public:
    AJiggleCube();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBoxComponent> Body;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Surface;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraComponent> Simulation;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UPhysicsHandleComponent> Grab;
    UPROPERTY(EditAnywhere, Category="Preview") bool bPreviewControls = true;
    /** Local degrees per second supplied once per airborne interval. */
    UPROPERTY(EditAnywhere, Category="Preview") FVector AirSpin = FVector(50,135,35);
    /** Offset from the body centre where inertial acceleration is sampled, in local cm. */
    UPROPERTY(EditAnywhere, Category="Preview") FVector MotionSample = FVector::ZeroVector;
private:
    void UpdateAirSpin();
    bool bSpinApplied = false;
    void HandleControls(float Dt);
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Offsets;
    FVector PreviousVelocity = FVector::ZeroVector;
    FVector PreviousLocation = FVector::ZeroVector;
    FVector FilteredAcceleration = FVector::ZeroVector;
    float GrabDistance = 0;
};
