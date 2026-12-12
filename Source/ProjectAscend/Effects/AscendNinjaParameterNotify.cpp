#include "Effects/AscendNinjaParameterNotify.h"
#include "Serialization/CustomVersion.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "FluidNinjaCppComponent.h"
#include "Character/Base/AscendCharacterBase.h"

namespace
{
    const FGuid ParameterVersion(0x590648c2, 0x013e477f, 0x8b515754, 0xdc378652);
    const FCustomVersionRegistration RegisterParameterVersion(ParameterVersion, 1, TEXT("AscendNinjaParameter"));
}

bool FAscendNinjaParameterCurve::Serialize(FArchive& Ar)
{
    Ar.UsingCustomVersion(ParameterVersion);
    return false; // Keep UE tagged property serialization.
}

void FAscendNinjaParameterCurve::PostSerialize(const FArchive& Ar)
{
    if (!Ar.IsPersistent()) return;
    if (Ar.IsLoading() && Ar.CustomVer(ParameterVersion) < 1)
    {
        const FRichCurve* Rich = Curve.GetRichCurveConst();
        bUseCurve = Curve.ExternalCurve != nullptr || Rich->GetNumKeys() > 0;
        if (!bUseCurve) Value = Rich->Eval(0.f);
    }
}

UAscendNinjaParameterNotify::UAscendNinjaParameterNotify() { bIsNativeBranchingPoint = true; }

TArray<FFluidNinjaScalarOverride> UAscendNinjaParameterNotify::Evaluate(float Alpha) const
{
    return FAscendNinjaParameterCurve::EvaluateTracks(Parameters, Alpha);
}

TArray<FFluidNinjaScalarOverride> FAscendNinjaParameterCurve::EvaluateTracks(const TArray<FAscendNinjaParameterCurve>& Tracks, float Alpha)
{
    TArray<FFluidNinjaScalarOverride> Values;
    for (const auto& Track : Tracks)
    {
        FFluidNinjaScalarOverride& Value = Values.AddDefaulted_GetRef();
        Value.Parameter = Track.Parameter;
        Value.Mode = Track.Mode;
        Value.Value = Track.bUseCurve ? Track.Curve.GetRichCurveConst()->Eval(FMath::Clamp(Alpha, 0.f, 1.f)) : Track.Value;
    }
    return Values;
}

void UAscendNinjaParameterNotify::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (!Owner || Owner->GetNetMode() == NM_DedicatedServer || !Owner->FindComponentByClass<UFluidNinjaCppComponent>()) return;
    auto* Component = Owner->FindComponentByClass<UAscendNinjaParameterComponent>();
    if (!Component)
    {
        Component = NewObject<UAscendNinjaParameterComponent>(Owner);
        Owner->AddInstanceComponent(Component);
        Component->RegisterComponent();
    }
    Component->BeginWindow(this, Payload);
}

void UAscendNinjaParameterNotify::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (auto* Component = Owner ? Owner->FindComponentByClass<UAscendNinjaParameterComponent>() : nullptr)
        Component->EndWindow(this, Payload);
}

UAscendNinjaParameterComponent::UAscendNinjaParameterComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UAscendNinjaParameterComponent::BeginWindow(UAscendNinjaParameterNotify* Notify, FBranchingPointNotifyPayload& Payload)
{
    auto* Anim = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetAnimInstance() : nullptr;
    auto* Instance = Anim ? Anim->GetMontageInstanceForID(Payload.MontageInstanceID) : nullptr;
    auto* Canvas = GetOwner()->FindComponentByClass<UFluidNinjaCppComponent>();
    if (!Notify || !Payload.NotifyEvent || !Instance || !Instance->IsActive() || Instance->Montage != Payload.SequenceAsset || !Canvas) return;
    for (int32 I = Windows.Num() - 1; I >= 0; --I)
        if (Windows[I].Notify == Notify && Windows[I].Anim == Anim && Windows[I].InstanceID == Payload.MontageInstanceID)
            RemoveWindow(I);
    const TArray<FName> Allowed = Canvas->GetRuntimeScalarNames();
    for (const auto& Track : Notify->Parameters)
        if (!Allowed.Contains(Track.Parameter))
            UE_LOG(LogTemp, Warning, TEXT("Ninja Parameter Curves: unsupported scalar '%s' in %s"), *Track.Parameter.ToString(), *GetNameSafe(Payload.SequenceAsset));
    FWindow& W = Windows.AddDefaulted_GetRef();
    W.Notify = Notify; W.Anim = Anim; W.Canvas = Canvas; W.InstanceID = Payload.MontageInstanceID;
    W.Start = Payload.NotifyEvent->GetTriggerTime(); W.Duration = FMath::Max(Payload.NotifyEvent->GetDuration(), SMALL_NUMBER);
    W.Handle = Canvas->AddScalarOverride(Notify->Evaluate((Instance->GetPosition() - W.Start) / W.Duration), Notify->Priority);
    AddTickPrerequisiteComponent(Payload.SkelMeshComponent);
    Canvas->AddTickPrerequisiteComponent(this);
    SetComponentTickEnabled(true);
}

void UAscendNinjaParameterComponent::RemoveWindow(int32 Index)
{
    if (auto* Canvas = Windows[Index].Canvas.Get()) Canvas->RemoveScalarOverride(Windows[Index].Handle);
    Windows.RemoveAt(Index);
    if (Windows.IsEmpty()) SetComponentTickEnabled(false);
}

void UAscendNinjaParameterComponent::EndWindow(UAscendNinjaParameterNotify* Notify, FBranchingPointNotifyPayload& Payload)
{
    for (int32 I = Windows.Num() - 1; I >= 0; --I)
    {
        FWindow& W = Windows[I];
        if (W.Notify != Notify || W.InstanceID != Payload.MontageInstanceID ||
            W.Anim != (Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetAnimInstance() : nullptr)) continue;
        auto* Instance = W.Anim.IsValid() ? W.Anim->GetMontageInstanceForID(W.InstanceID) : nullptr;
        if (Notify->bHoldUntilMontageEnds && Payload.bReachedEnd && Instance && Instance->IsActive() && W.Canvas.IsValid())
        {
            W.bEnded = true;
            W.Canvas->UpdateScalarOverride(W.Handle, Notify->Evaluate(1.f));
        }
        else RemoveWindow(I);
    }
}

void UAscendNinjaParameterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, TickType, Tick);
    const auto* Character = Cast<AAscendCharacterBase>(GetOwner());
    for (int32 I = Windows.Num() - 1; I >= 0; --I)
    {
        FWindow& W = Windows[I];
        auto* Instance = W.Anim.IsValid() ? W.Anim->GetMontageInstanceForID(W.InstanceID) : nullptr;
        auto* Notify = W.Notify.Get();
        const auto* Mesh = W.Anim.IsValid() ? W.Anim->GetSkelMeshComponent() : nullptr;
        if (!Notify || !W.Canvas.IsValid() || !Mesh || Mesh->GetAnimInstance() != W.Anim.Get() || !Instance || !Instance->IsActive() ||
            (Character && (Character->IsDead() || Character->IsStaggered())) || Instance->GetPosition() < W.Start - KINDA_SMALL_NUMBER)
        { RemoveWindow(I); continue; }
        const float Alpha = (Instance->GetPosition() - W.Start) / W.Duration;
        if (Alpha >= 1.f && !Notify->bHoldUntilMontageEnds) { RemoveWindow(I); continue; }
        W.Canvas->UpdateScalarOverride(W.Handle, Notify->Evaluate(W.bEnded ? 1.f : Alpha));
    }
}

void UAscendNinjaParameterComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    for (int32 I = Windows.Num() - 1; I >= 0; --I) RemoveWindow(I);
    if (auto* Canvas = GetOwner()->FindComponentByClass<UFluidNinjaCppComponent>()) Canvas->RemoveTickPrerequisiteComponent(this);
    Super::EndPlay(Reason);
}
