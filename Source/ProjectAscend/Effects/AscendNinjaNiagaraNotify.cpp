#include "Effects/AscendNinjaNiagaraNotify.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimMontage.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"

UFXSystemComponent* UAscendNinjaNiagaraNotify::SpawnEffect(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation)
{
    if (!IsValid(MeshComp) || !Template || !MeshComp->GetWorld() || MeshComp->GetNetMode() == NM_DedicatedServer) return nullptr;
    AActor* Owner = MeshComp->GetOwner();
    USceneComponent* Target = MeshComp;
    FName TargetSocket = SocketName;
    if (AttachmentTarget == EAscendNinjaAttachmentTarget::PrimaryWeapon)
    {
        auto* Combat = Owner ? Owner->FindComponentByClass<UAscendMeleeCombatComponent>() : nullptr;
        Target = Combat ? Combat->GetWeaponVisual() : nullptr;
        if (MeshComp->GetWorld()->WorldType == EWorldType::EditorPreview)
            for (USceneComponent* Child : MeshComp->GetAttachChildren())
                if (IsValid(Child) && Child->GetAttachSocketName() == TEXT("AscendPreviewWeapon")) { Target = Child; break; }
        TargetSocket = WeaponSocketName;
        if (!IsValid(Target) || (!TargetSocket.IsNone() && !Target->DoesSocketExist(TargetSocket)))
        {
            UE_LOG(LogTemp, Warning, TEXT("Ninja Notify: primary weapon or weapon socket '%s' missing on %s"),
                *TargetSocket.ToString(), *GetNameSafe(Owner));
            return nullptr;
        }
    }
    UNiagaraComponent* FX = nullptr;
    if (Attached)
        FX = UNiagaraFunctionLibrary::SpawnSystemAttached(Template, Target, TargetSocket, LocationOffset,
            RotationOffset, EAttachLocation::KeepRelativeOffset, true, false);
    else
    {
        const FTransform Socket = Target->GetSocketTransform(TargetSocket);
        FX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(MeshComp->GetWorld(), Template,
            Socket.TransformPosition(LocationOffset), (Socket.GetRotation() * RotationOffset.Quaternion()).Rotator(),
            FVector::OneVector, true, false);
    }
    if (!FX) return nullptr;
    FX->SetUsingAbsoluteScale(bAbsoluteScale);
    FX->SetRelativeScale3D(Scale);
    FX->AddTickPrerequisiteComponent(MeshComp);
    if (Target != MeshComp) FX->AddTickPrerequisiteComponent(Target);
    if (bBindNinjaCanvas && Owner && MeshComp->GetWorld()->IsGameWorld())
    {
        auto* Binding = Owner->FindComponentByClass<UAscendNinjaCanvasBindingComponent>();
        if (!Binding)
        {
            Binding = NewObject<UAscendNinjaCanvasBindingComponent>(Owner);
            Owner->AddInstanceComponent(Binding);
            Binding->RegisterComponent();
        }
        Binding->AddTickPrerequisiteComponent(MeshComp);
        if (Target != MeshComp) Binding->AddTickPrerequisiteComponent(Target);
        if (!Binding->BindNiagara(FX, SourceParticlesLocalSpace))
            UE_LOG(LogTemp, Warning, TEXT("Ninja Notify: %s has no player canvas capture parameters"), *GetNameSafe(Template));
    }
    // Discovery restarts an already active system when installing its wind DI.
    // Bind before the first activation so a one-shot cannot replay its burst.
    if (auto* Wind = MeshComp->GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
        if (auto* FieldActor = Wind->GetActiveField())
            if (FieldActor->Field) FieldActor->Field->BindNiagara(FX);
    FX->Activate(true);
    const TWeakObjectPtr<UNiagaraComponent> WeakFX(FX);
    FTimerHandle Cleanup;
    MeshComp->GetWorld()->GetTimerManager().SetTimer(Cleanup, [WeakFX]()
    {
        if (WeakFX.IsValid()) WeakFX->DestroyComponent();
    }, FMath::Max(MaxLifetime, .1f), false);
    return FX;
}

int32 UAscendNinjaNiagaraNotify::UpgradeMontageNotifies(UAnimMontage* Montage, UNiagaraSystem* System, bool LocalSpace)
{
#if WITH_EDITOR
    if (!Montage || !System) return 0;
    int32 Count = 0;
    for (FAnimNotifyEvent& Event : Montage->Notifies)
    {
        auto* Old = Cast<UAnimNotify_PlayNiagaraEffect>(Event.Notify);
        if (!Old || Old->Template != System) continue;
        Montage->Modify();
        auto* Replacement = Cast<UAscendNinjaNiagaraNotify>(Old);
        if (!Replacement)
        {
            Replacement = NewObject<UAscendNinjaNiagaraNotify>(Montage, NAME_None, RF_Transactional);
            Replacement->Template = Old->Template;
            Replacement->LocationOffset = Old->LocationOffset;
            Replacement->RotationOffset = Old->RotationOffset;
            Replacement->Scale = Old->Scale;
            Replacement->bAbsoluteScale = Old->bAbsoluteScale;
            Replacement->Attached = Old->Attached;
            Replacement->SocketName = Old->SocketName;
            Replacement->bShouldFireInEditor = Old->bShouldFireInEditor;
            Event.Notify = Replacement;
        }
        Replacement->SourceParticlesLocalSpace = LocalSpace;
        ++Count;
    }
    if (Count) { Montage->RefreshCacheData(); Montage->MarkPackageDirty(); }
    return Count;
#else
    return 0;
#endif
}
