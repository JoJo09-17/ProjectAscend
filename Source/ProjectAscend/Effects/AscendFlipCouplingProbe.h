#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendFlipCouplingProbe.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UFluidNinjaCppComponent;
class UTextureRenderTarget2D;

// Isolated DevelopmentMap experiment. Each instance has its own grid and particle history.
UCLASS()
class PROJECTASCEND_API AAscendFlipCouplingProbe : public AActor
{
    GENERATED_BODY()
public:
    AAscendFlipCouplingProbe();
#if WITH_EDITOR
    UFUNCTION(BlueprintCallable, Category="Comparison")
    static TArray<FString> ConfigureTestSystem(UNiagaraSystem* System);
#endif
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION(BlueprintCallable, Category="Comparison")
    void SetCaptureTimings(bool bCapture);
    UPROPERTY(Transient, BlueprintReadOnly, Category="Comparison")
    TMap<FName, int64> StageMicroseconds;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Comparison")
    int32 ProfiledFrames = 0;
    UPROPERTY(EditAnywhere, Category="Comparison") TObjectPtr<UNiagaraSystem> TestSystem;
    UPROPERTY(EditAnywhere, Category="Comparison") bool bVelocityFeedback = true;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UFluidNinjaCppComponent> Canvas;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraComponent> Particles;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> WaterSurface;
    UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UTextureRenderTarget2D> ParticleSamples;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> SourceGrid;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> FeedbackGrid;
    UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UTextureRenderTarget2D> SurfaceField;
private:
    TSharedPtr<struct FNiagaraGpuProfilerListener> Listener;
    float Elapsed = 0.f;
    void StartTrial();
};


