#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Components/ActorComponent.h"
#include "Curves/CurveFloat.h"
#include "FluidNinjaScalarOverride.h"
#include "AscendNinjaParameterNotify.generated.h"

class UFluidNinjaCppComponent;
class UAnimInstance;

USTRUCT(BlueprintType)
struct FAscendNinjaParameterCurve
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Ninja", meta=(GetOptions="FluidNinjaCpp.FluidNinjaCppComponent.GetRuntimeScalarNames"))
    FName Parameter = TEXT("Speed");
    UPROPERTY(EditAnywhere, Category="Ninja") EFluidNinjaScalarMode Mode = EFluidNinjaScalarMode::Multiply;
    UPROPERTY(EditAnywhere, Category="Ninja") bool bUseCurve = false;
    UPROPERTY(EditAnywhere, Category="Ninja", meta=(EditCondition="!bUseCurve", EditConditionHides)) float Value = 1.f;
    bool Serialize(FArchive& Ar);
    void PostSerialize(const FArchive& Ar);
    /** X is normalized notify time (0..1). Supports inline keys or a CurveFloat asset. */
    UPROPERTY(EditAnywhere, Category="Ninja", meta=(EditCondition="bUseCurve", EditConditionHides)) FRuntimeFloatCurve Curve;
    static TArray<FFluidNinjaScalarOverride> EvaluateTracks(const TArray<FAscendNinjaParameterCurve>& Tracks, float Alpha);
    FAscendNinjaParameterCurve() { Curve.GetRichCurve()->SetDefaultValue(1.f); }
};

template<> struct TStructOpsTypeTraits<FAscendNinjaParameterCurve> : TStructOpsTypeTraitsBase2<FAscendNinjaParameterCurve>
{
    enum { WithSerializer = true, WithPostSerialize = true };
};

UCLASS(EditInlineNew, meta=(DisplayName="Ninja Parameter Curves"))
class PROJECTASCEND_API UAscendNinjaParameterNotify : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UAscendNinjaParameterNotify();
    UPROPERTY(EditAnywhere, Category="Ninja", meta=(TitleProperty="Parameter")) TArray<FAscendNinjaParameterCurve> Parameters;
    /** Higher priority wins per parameter; latest window wins ties. */
    UPROPERTY(EditAnywhere, Category="Ninja") int32 Priority = 0;
    /** Hold the final curve value after the window, until montage blend-out or interruption. */
    UPROPERTY(EditAnywhere, Category="Ninja") bool bHoldUntilMontageEnds = true;
    virtual FString GetNotifyName_Implementation() const override { return TEXT("Ninja Parameter Curves"); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
    TArray<FFluidNinjaScalarOverride> Evaluate(float Alpha) const;
};

/** Per-actor state, never stored on the shared notify asset. */
UCLASS()
class PROJECTASCEND_API UAscendNinjaParameterComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAscendNinjaParameterComponent();
    void BeginWindow(UAscendNinjaParameterNotify* Notify, FBranchingPointNotifyPayload& Payload);
    void EndWindow(UAscendNinjaParameterNotify* Notify, FBranchingPointNotifyPayload& Payload);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    struct FWindow
    {
        TWeakObjectPtr<UAscendNinjaParameterNotify> Notify;
        TWeakObjectPtr<UAnimInstance> Anim;
        TWeakObjectPtr<UFluidNinjaCppComponent> Canvas;
        int32 InstanceID = INDEX_NONE;
        int32 Handle = INDEX_NONE;
        float Start = 0.f;
        float Duration = 0.f;
        bool bEnded = false;
    };
    TArray<FWindow> Windows;
    void RemoveWindow(int32 Index);
};
