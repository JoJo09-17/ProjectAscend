#include "Effects/AscendWeaponNiagaraNotify.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Combat/AscendMeleeProfile.h"

UAscendWeaponNiagaraNotify::UAscendWeaponNiagaraNotify() { bIsNativeBranchingPoint = true; }

void UAscendWeaponNiagaraNotify::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    AActor* Owner = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (!Owner || Owner->GetNetMode() == NM_DedicatedServer ||
        (!Owner->GetWorld()->IsGameWorld() && Owner->GetWorld()->WorldType != EWorldType::EditorPreview)) return;
    auto* Driver = Owner->FindComponentByClass<UAscendWeaponNiagaraComponent>();
    if (!Driver)
    {
        Driver = NewObject<UAscendWeaponNiagaraComponent>(Owner);
        Owner->AddInstanceComponent(Driver);
        Driver->RegisterComponent();
    }
    Driver->BeginWindow(this, Payload);
}

void UAscendWeaponNiagaraNotify::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    AActor* Owner = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (auto* Driver = Owner ? Owner->FindComponentByClass<UAscendWeaponNiagaraComponent>() : nullptr)
        Driver->EndWindow(this, Payload);
}

UAscendWeaponNiagaraComponent::UAscendWeaponNiagaraComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    bTickInEditor = true;
}

UNiagaraComponent* UAscendWeaponNiagaraComponent::BeginWindow(UAscendWeaponNiagaraNotify* Notify, FBranchingPointNotifyPayload& Payload)
{
    auto* Mesh = Payload.SkelMeshComponent;
    auto* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
    auto* Instance = Anim ? Anim->GetMontageInstanceForID(Payload.MontageInstanceID) : nullptr;
    auto* Combat = GetOwner()->FindComponentByClass<UAscendMeleeCombatComponent>();
    auto* Weapon = Combat ? Combat->GetWeaponVisual() : nullptr;
    const bool bPreview = GetWorld()->WorldType == EWorldType::EditorPreview;
    if (bPreview && Mesh)
        for (USceneComponent* Child : Mesh->GetAttachChildren())
            if (Child && Child->GetAttachSocketName() == TEXT("AscendPreviewWeapon")) { Weapon = Child; break; }
    if (!Notify || !Notify->NiagaraSystem || !Payload.NotifyEvent || !IsValid(Weapon) ||
        (!bPreview && (!Instance || !Instance->IsActive() || Instance->Montage != Payload.SequenceAsset)) ||
        GetOwner()->GetNetMode() == NM_DedicatedServer) return nullptr;
    for (const auto& P : Playbacks)
        if (!P.bStopped && P.Notify == Notify && P.Anim == Anim && P.InstanceID == Payload.MontageInstanceID)
            return P.FX.Get();
    if (!Notify->SocketName.IsNone() && !Weapon->DoesSocketExist(Notify->SocketName))
    {
        UE_LOG(LogTemp, Warning, TEXT("Play Niagara on Weapon: socket '%s' missing on %s (%s)"),
            *Notify->SocketName.ToString(), *GetNameSafe(Weapon), *GetNameSafe(GetOwner()));
        return nullptr;
    }
    auto* FX = UNiagaraFunctionLibrary::SpawnSystemAttached(Notify->NiagaraSystem, Weapon, Notify->SocketName,
        Notify->LocationOffset, Notify->RotationOffset, Notify->Scale, EAttachLocation::KeepRelativeOffset,
        true, ENCPoolMethod::None, false, false);
    if (!FX) return nullptr;
    FX->SetForceSolo(true);
    FX->SetTickGroup(TG_PostUpdateWork);
    FX->AddTickPrerequisiteComponent(Mesh);
    FX->AddTickPrerequisiteComponent(Weapon);
    FX->AddTickPrerequisiteComponent(this);
    AddTickPrerequisiteComponent(Mesh);
    // Wind discovery must not restart a ribbon that has already emitted particles.
    if (auto* Wind = GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
        if (auto* Field = Wind->GetActiveField())
            if (Field->Field) Field->Field->BindNiagara(FX);
    FPlayback& P = Playbacks.AddDefaulted_GetRef();
    P.Notify = Notify; P.Anim = Anim; P.Weapon = Weapon; P.FX = FX; P.InstanceID = Payload.MontageInstanceID;
    P.bPreview = bPreview;
    P.Start = Payload.NotifyEvent->GetTriggerTime(); P.End = P.Start + Payload.NotifyEvent->GetDuration();
    P.TailRemaining = FMath::IsFinite(Notify->TailLifetime) ? FMath::Max(Notify->TailLifetime, .1f) : 3.f;
    SetComponentTickEnabled(true);
    FX->Activate(true);
    return FX;
}

void UAscendWeaponNiagaraComponent::Stop(FPlayback& P)
{
    if (P.bStopped) return;
    P.bStopped = true;
    if (auto* FX = P.FX.Get()) FX->Deactivate();
}

void UAscendWeaponNiagaraComponent::EndWindow(UAscendWeaponNiagaraNotify* Notify, FBranchingPointNotifyPayload& Payload)
{
    for (auto& P : Playbacks)
        if (P.Notify == Notify && P.InstanceID == Payload.MontageInstanceID &&
            P.Anim == (Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetAnimInstance() : nullptr)) Stop(P);
}

void UAscendWeaponNiagaraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, TickType, Tick);
    const auto* Character = Cast<AAscendCharacterBase>(GetOwner());
    const auto* Combat = GetOwner()->FindComponentByClass<UAscendMeleeCombatComponent>();
    for (int32 I = Playbacks.Num() - 1; I >= 0; --I)
    {
        auto& P = Playbacks[I];
        auto* FX = P.FX.Get();
        if (!FX) { Playbacks.RemoveAt(I); continue; }
        auto* Instance = P.Anim.IsValid() ? P.Anim->GetMontageInstanceForID(P.InstanceID) : nullptr;
        const auto* Mesh = P.Anim.IsValid() ? P.Anim->GetSkelMeshComponent() : nullptr;
        if (!P.Notify.IsValid() || !P.Weapon.IsValid()) Stop(P);
        if (P.bPreview)
        {
            P.PreviewIdle += DeltaTime;
            // Scrubbing or stopping preview playback may omit End Notify.
            if (P.PreviewIdle > .5f) Stop(P);
        }
        else if (!Combat || Combat->GetWeaponVisual() != P.Weapon.Get() ||
            !Mesh || Mesh->GetAnimInstance() != P.Anim.Get() || !Instance || !Instance->IsActive() ||
            Instance->GetPosition() < P.Start - KINDA_SMALL_NUMBER || Instance->GetPosition() >= P.End ||
            (Character && (Character->IsDead() || Character->IsStaggered()))) Stop(P);
        if (P.bStopped)
        {
            P.TailRemaining -= DeltaTime;
            if (P.TailRemaining <= 0.f)
            { FX->DestroyComponent(); Playbacks.RemoveAt(I); }
        }
    }
    if (Playbacks.IsEmpty()) SetComponentTickEnabled(false);
}

void UAscendWeaponNiagaraComponent::DestroyAll()
{
    for (auto& P : Playbacks) if (auto* FX = P.FX.Get()) FX->DestroyComponent();
    Playbacks.Reset();
    SetComponentTickEnabled(false);
}

void UAscendWeaponNiagaraComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    DestroyAll();
    Super::EndPlay(Reason);
}

void UAscendWeaponNiagaraComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    DestroyAll();
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UAscendWeaponNiagaraComponent::TouchPreview(UAscendWeaponNiagaraNotify* Notify)
{
    for (auto& P : Playbacks) if (P.bPreview && P.Notify == Notify) P.PreviewIdle = 0.f;
}

void UAscendWeaponNiagaraNotify::NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, float Duration, const FAnimNotifyEventReference& Reference)
{
    if (!Mesh || Mesh->GetWorld()->WorldType != EWorldType::EditorPreview) return;
    FAnimNotifyEvent Event; Event.SetDuration(Duration);
    FBranchingPointNotifyPayload Payload(Mesh, Animation, &Event, INDEX_NONE);
    BranchingPointNotifyBegin(Payload);
}

void UAscendWeaponNiagaraNotify::NotifyTick(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, float DeltaTime, const FAnimNotifyEventReference& Reference)
{
    if (Mesh && Mesh->GetOwner())
        if (auto* Driver = Mesh->GetOwner()->FindComponentByClass<UAscendWeaponNiagaraComponent>()) Driver->TouchPreview(this);
}

void UAscendWeaponNiagaraNotify::NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Reference)
{
    if (!Mesh || Mesh->GetWorld()->WorldType != EWorldType::EditorPreview) return;
    FBranchingPointNotifyPayload Payload(Mesh, Animation, nullptr, INDEX_NONE);
    BranchingPointNotifyEnd(Payload);
}

bool UAscendWeaponNiagaraNotify::ConfigurePreviewWeapon(USkeletalMesh* Mesh, UAscendMeleeProfile* Profile)
{
#if WITH_EDITOR
    if (!Mesh || !Profile || Profile->WeaponAttachments.IsEmpty()) return false;
    const auto& Attachment = Profile->WeaponAttachments[0];
    UObject* Asset = Attachment.StaticMesh ? static_cast<UObject*>(Attachment.StaticMesh.Get()) : Attachment.SkeletalMesh.Get();
    if (!Asset || Mesh->GetRefSkeleton().FindBoneIndex(Attachment.Bone) == INDEX_NONE) return false;
    const FName SocketName(TEXT("AscendPreviewWeapon"));
    Mesh->Modify();
    USkeletalMeshSocket* Socket = nullptr;
    for (USkeletalMeshSocket* Existing : Mesh->GetMeshOnlySocketList())
        if (Existing && Existing->SocketName == SocketName) { Socket = Existing; break; }
    if (!Socket)
    {
        Socket = NewObject<USkeletalMeshSocket>(Mesh, NAME_None, RF_Transactional);
        Mesh->GetMeshOnlySocketList().Add(Socket);
    }
    Socket->Modify(); Socket->SocketName = SocketName; Socket->BoneName = Attachment.Bone;
    Socket->RelativeLocation = Attachment.Offset.GetLocation();
    Socket->RelativeRotation = Attachment.Offset.Rotator();
    Socket->RelativeScale = Attachment.Offset.GetScale3D();
    auto& Container = Mesh->GetPreviewAttachedAssetContainer();
    for (int32 I = Container.Num() - 1; I >= 0; --I)
        if (Container[I].AttachedTo == SocketName)
            Container.RemoveAttachedObject(Container[I].GetAttachedObject(), SocketName);
    Container.AddAttachedObject(Asset, SocketName);
    Mesh->PostEditChange(); Mesh->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}
