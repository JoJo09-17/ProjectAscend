#include "Effects/AscendElementFX.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/ActiveMontageInstanceScope.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"

const FAscendElementFXCue* UAscendElementFXSet::Resolve(FName Cue,EAscendElement Element) const
{
    if (const auto* Profile=Elements.Find(Element); Profile && *Profile)
        if (const auto* Entry=(*Profile)->Cues.Find(Cue))
        {
            if (Entry->Mode==EAscendFXOverride::Disabled) return nullptr;
            if (Entry->Mode==EAscendFXOverride::Replace) return Entry;
        }
    const auto* Entry=DefaultProfile ? DefaultProfile->Cues.Find(Cue) : nullptr;
    return Entry && Entry->Mode==EAscendFXOverride::Replace ? Entry : nullptr;
}

EAscendElement UAscendElementFXSet::ElementFor(const USkeletalMeshComponent* Mesh) const
{
    if (Mesh && Mesh->GetWorld() && Mesh->GetWorld()->WorldType==EWorldType::EditorPreview) return PreviewElement;
    const auto* ElementComponent=Mesh && Mesh->GetOwner() ? Mesh->GetOwner()->FindComponentByClass<UAscendElementComponent>() : nullptr;
    return ElementComponent ? ElementComponent->GetElement() : EAscendElement::None;
}

// Bursts retain normal queued-notify semantics. Two native branching points at
// the same time compete in UE, which can drop a burst beside a Canvas window.
UAscendElementFXNotify::UAscendElementFXNotify() { bIsNativeBranchingPoint=false; }
UAscendElementFXWindow::UAscendElementFXWindow() { bIsNativeBranchingPoint=true; }
void UAscendElementFXNotify::BranchingPointNotify(FBranchingPointNotifyPayload& P)
{ if (auto* Driver=UAscendElementFXComponent::Get(P.SkelMeshComponent)) Driver->Begin(this,Set,Cue,P,false); }
void UAscendElementFXNotify::Notify(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference& Reference)
{
    if (!Mesh || !Mesh->GetWorld()) return;
    const bool bPreview=Mesh->GetWorld()->WorldType==EWorldType::EditorPreview;
    const auto* Context=Reference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
    if (!bPreview && !Context) return;
    FAnimNotifyEvent Event=Reference.GetNotify() ? *Reference.GetNotify() : FAnimNotifyEvent();
    FBranchingPointNotifyPayload P(Mesh,Animation,&Event,Context ? Context->MontageInstanceID : INDEX_NONE); BranchingPointNotify(P);
}
void UAscendElementFXWindow::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& P)
{ if (auto* Driver=UAscendElementFXComponent::Get(P.SkelMeshComponent)) Driver->Begin(this,Set,Cue,P,true); }
void UAscendElementFXWindow::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& P)
{
    if (P.SkelMeshComponent && P.SkelMeshComponent->GetOwner())
        if (auto* Driver=P.SkelMeshComponent->GetOwner()->FindComponentByClass<UAscendElementFXComponent>()) Driver->End(this,P);
}
void UAscendElementFXWindow::NotifyBegin(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,float Duration,const FAnimNotifyEventReference& Reference)
{
    if (!Mesh || !Mesh->GetWorld() || Mesh->GetWorld()->WorldType!=EWorldType::EditorPreview) return;
    FAnimNotifyEvent Event; Event.SetDuration(Duration);
    FBranchingPointNotifyPayload P(Mesh,Animation,&Event,INDEX_NONE); BranchingPointNotifyBegin(P);
}
void UAscendElementFXWindow::NotifyTick(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,float DeltaTime,const FAnimNotifyEventReference& Reference)
{
    if (Mesh && Mesh->GetOwner())
        if (auto* Driver=Mesh->GetOwner()->FindComponentByClass<UAscendElementFXComponent>()) Driver->Touch(this);
}
void UAscendElementFXWindow::NotifyEnd(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference& Reference)
{
    if (!Mesh || !Mesh->GetWorld() || Mesh->GetWorld()->WorldType!=EWorldType::EditorPreview) return;
    FBranchingPointNotifyPayload P(Mesh,Animation,nullptr,INDEX_NONE); BranchingPointNotifyEnd(P);
}

UAscendElementFXComponent::UAscendElementFXComponent()
{ PrimaryComponentTick.bCanEverTick=true; PrimaryComponentTick.bStartWithTickEnabled=false; PrimaryComponentTick.TickGroup=TG_PostUpdateWork; bTickInEditor=true; }
UAscendElementFXComponent* UAscendElementFXComponent::Get(USkeletalMeshComponent* Mesh)
{
    auto* Owner=Mesh ? Mesh->GetOwner() : nullptr;
    if (!Owner || !Owner->GetWorld() || Owner->GetNetMode()==NM_DedicatedServer) return nullptr;
    auto* Driver=Owner->FindComponentByClass<UAscendElementFXComponent>();
    if (!Driver)
    { Driver=NewObject<UAscendElementFXComponent>(Owner); Owner->AddInstanceComponent(Driver); Driver->RegisterComponent(); }
    return Driver;
}
void UAscendElementFXComponent::Begin(UObject* Marker,UAscendElementFXSet* Set,FName Cue,FBranchingPointNotifyPayload& Payload,bool bWindow)
{
    if (!Set || !Payload.SkelMeshComponent || !Payload.NotifyEvent) return;
    auto* Anim=Payload.SkelMeshComponent->GetAnimInstance();
    const bool bPreview=GetWorld()->WorldType==EWorldType::EditorPreview;
    auto* Instance=Anim ? Anim->GetMontageInstanceForID(Payload.MontageInstanceID) : nullptr;
    if (!bPreview && (!Instance || !Instance->IsActive() || Instance->Montage!=Payload.SequenceAsset)) return;
    const auto* Recipe=Set->Resolve(Cue,Set->ElementFor(Payload.SkelMeshComponent));
    if (!Recipe) return;
    for (const auto& Existing:Playbacks)
        if (!Existing.bEnded && Existing.Marker==Marker && Existing.Mesh==Payload.SkelMeshComponent && Existing.InstanceID==Payload.MontageInstanceID) return;
    // A looping skill re-enters the same event within one montage instance.
    // Retire its previous ended window, including held Canvas overrides, before
    // starting the next pass; otherwise each loop retains another override.
    for (int32 I=Playbacks.Num()-1; I>=0; --I)
        if (Playbacks[I].bEnded && Playbacks[I].Marker==Marker && Playbacks[I].Mesh==Payload.SkelMeshComponent && Playbacks[I].InstanceID==Payload.MontageInstanceID)
        { Stop(Playbacks[I],false); Playbacks.RemoveAt(I); }
    FAscendElementFXPlayback P;
    P.Marker=Marker; P.Set=Set; P.Mesh=Payload.SkelMeshComponent; P.Anim=Anim; P.Animation=Payload.SequenceAsset;
    P.InstanceID=Payload.MontageInstanceID; P.Event=*Payload.NotifyEvent; P.bPreview=bPreview;
    for (UAscendNinjaNiagaraNotify* Burst:Recipe->Bursts)
        if (Burst) if (auto* FX=Cast<UNiagaraComponent>(Burst->PlayConfiguredEffect(Payload.SkelMeshComponent,Payload.SequenceAsset))) P.Bursts.Add(FX);
    if (bWindow)
    {
        // Keep actor-local copies so two cue windows can reuse one preset safely.
        for (UAscendWeaponNiagaraNotify* Trail:Recipe->WeaponTrails) if (Trail) P.States.Add(DuplicateObject<UAscendWeaponNiagaraNotify>(Trail,this,MakeUniqueObjectName(this,Trail->GetClass())));
        for (UAscendNinjaParameterNotify* Curve:Recipe->CanvasParameters) if (Curve) P.States.Add(DuplicateObject<UAscendNinjaParameterNotify>(Curve,this,MakeUniqueObjectName(this,Curve->GetClass())));
        for (UAnimNotifyState* State:P.States) State->BranchingPointNotifyBegin(Payload);
    }
    else P.bEnded=true;
    Playbacks.Add(MoveTemp(P)); ++ResolvedEventCount;
    AddTickPrerequisiteComponent(Payload.SkelMeshComponent); SetComponentTickEnabled(true);
}
void UAscendElementFXComponent::Stop(FAscendElementFXPlayback& P,bool bNaturalEnd)
{
    if (P.Mesh.IsValid())
    {
        FBranchingPointNotifyPayload Payload(P.Mesh.Get(),P.Animation.Get(),&P.Event,P.InstanceID,bNaturalEnd);
        for (UAnimNotifyState* State:P.States) if (State) State->BranchingPointNotifyEnd(Payload);
    }
    if (!bNaturalEnd) for (auto& Burst:P.Bursts) if (Burst.IsValid()) Burst->Deactivate();
    P.bEnded=true;
}
void UAscendElementFXComponent::End(UObject* Marker,FBranchingPointNotifyPayload& Payload)
{
    for (auto& P:Playbacks)
        if (!P.bEnded && P.Marker==Marker && P.Mesh==Payload.SkelMeshComponent && P.InstanceID==Payload.MontageInstanceID) Stop(P,Payload.bReachedEnd);
}
void UAscendElementFXComponent::Touch(UObject* Marker)
{
    for (auto& P:Playbacks) if (P.bPreview && !P.bEnded && P.Marker==Marker)
    {
        P.PreviewIdle=0.f;
        if (auto* Driver=GetOwner()->FindComponentByClass<UAscendWeaponNiagaraComponent>())
            for (UAnimNotifyState* State:P.States) if (auto* Trail=Cast<UAscendWeaponNiagaraNotify>(State)) Driver->TouchPreview(Trail);
    }
}
void UAscendElementFXComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt,Type,Tick);
    const auto* Character=Cast<AAscendCharacterBase>(GetOwner());
    for (int32 I=Playbacks.Num()-1; I>=0; --I)
    {
        auto& P=Playbacks[I]; P.PreviewIdle+=Dt;
        auto* Instance=P.Anim.IsValid() ? P.Anim->GetMontageInstanceForID(P.InstanceID) : nullptr;
        const bool bExpired=P.bPreview ? (P.States.IsEmpty() ? P.PreviewIdle>5.f : (P.bEnded || P.PreviewIdle>.5f)) :
            (!P.Mesh.IsValid() || P.Mesh->GetAnimInstance()!=P.Anim.Get() || !Instance || !Instance->IsActive() || (Character && (Character->IsDead() || Character->IsStaggered())));
        if (bExpired) { Stop(P,false); Playbacks.RemoveAt(I); continue; }
        if (!P.bPreview && !P.bEnded && Instance->GetPosition()>=P.Event.GetTriggerTime()+P.Event.GetDuration()) Stop(P,true);
    }
    if (Playbacks.IsEmpty()) SetComponentTickEnabled(false);
}
void UAscendElementFXComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    for (auto& P:Playbacks) Stop(P,false);
    Playbacks.Reset(); Super::EndPlay(Reason);
}

int32 UAscendElementFXSet::MigrateMontage(UAnimMontage* Montage,UAscendElementFXProfile* FireProfile,FName Action)
{
#if WITH_EDITOR
    if (!Montage || !FireProfile || Action.IsNone()) return 0;
    int32 Count=0,TrailIndex=0,CurveIndex=0,BurstIndex=0;
    for (auto& Event:Montage->Notifies)
    {
        auto* Burst=Cast<UAscendNinjaNiagaraNotify>(Event.Notify);
        auto* Trail=Cast<UAscendWeaponNiagaraNotify>(Event.NotifyStateClass);
        auto* Curve=Cast<UAscendNinjaParameterNotify>(Event.NotifyStateClass);
        if (!Burst && !Trail && !Curve) continue;
        const FString Kind=Burst ? TEXT("Burst") : Trail ? TEXT("Trail") : TEXT("Canvas");
        const int32 Index=Burst ? ++BurstIndex : Trail ? ++TrailIndex : ++CurveIndex;
        const FName Key(*FString::Printf(TEXT("%s.%s%02d"),*Action.ToString(),*Kind,Index));
        // Refuse a partial rerun instead of silently overwriting artist tuning.
        if (FireProfile->Cues.Contains(Key)) return -1;
    }
    TrailIndex=CurveIndex=BurstIndex=0;
    Montage->Modify(); FireProfile->Modify();
    for (auto& Event:Montage->Notifies)
    {
        auto* Burst=Cast<UAscendNinjaNiagaraNotify>(Event.Notify);
        auto* Trail=Cast<UAscendWeaponNiagaraNotify>(Event.NotifyStateClass);
        auto* Curve=Cast<UAscendNinjaParameterNotify>(Event.NotifyStateClass);
        if (!Burst && !Trail && !Curve) continue;
        const FString Kind=Burst ? TEXT("Burst") : Trail ? TEXT("Trail") : TEXT("Canvas");
        const int32 Index=Burst ? ++BurstIndex : Trail ? ++TrailIndex : ++CurveIndex;
        const FName Key(*FString::Printf(TEXT("%s.%s%02d"),*Action.ToString(),*Kind,Index));
        auto& Recipe=FireProfile->Cues.Add(Key);
        if (Burst) Recipe.Bursts.Add(DuplicateObject<UAscendNinjaNiagaraNotify>(Burst,FireProfile,MakeUniqueObjectName(FireProfile,Burst->GetClass())));
        if (Trail) Recipe.WeaponTrails.Add(DuplicateObject<UAscendWeaponNiagaraNotify>(Trail,FireProfile,MakeUniqueObjectName(FireProfile,Trail->GetClass())));
        if (Curve) Recipe.CanvasParameters.Add(DuplicateObject<UAscendNinjaParameterNotify>(Curve,FireProfile,MakeUniqueObjectName(FireProfile,Curve->GetClass())));
        if (Burst)
        {
            auto* Marker=NewObject<UAscendElementFXNotify>(Montage,NAME_None,RF_Transactional);
            Marker->Set=this; Marker->Cue=Key; Marker->bShouldFireInEditor=Burst->bShouldFireInEditor;
            Event.Notify=Marker;
        }
        else
        {
            auto* Marker=NewObject<UAscendElementFXWindow>(Montage,NAME_None,RF_Transactional);
            Marker->Set=this; Marker->Cue=Key; Marker->bShouldFireInEditor=Event.NotifyStateClass->bShouldFireInEditor;
            Event.NotifyStateClass=Marker;
        }
        ++Count;
    }
    if (Count) { Montage->RefreshCacheData(); Montage->MarkPackageDirty(); FireProfile->MarkPackageDirty(); }
    return Count;
#else
    return 0;
#endif
}
