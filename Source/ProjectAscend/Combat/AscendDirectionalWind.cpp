#include "Combat/AscendCharacterWindComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

bool UAscendCharacterWindComponent::BeginDirectionalWind(const UAnimNotifyState* Token,const UAnimSequenceBase* Animation,
    int32 InstanceID,UAscendWindMotorProfile* MotorProfile,FVector Direction,FVector Offset,bool bWorldSpaceDirection)
{
    auto* Character=Cast<AAscendCharacterBase>(GetOwner());
    if (!Token || !MotorProfile || MotorProfile->MotorType!=EAscendWindMotorType::Directional || Direction.ContainsNaN() ||
        Direction.IsNearlyZero() || Offset.ContainsNaN() || !Character || Character->IsDead() || Character->IsStaggered() ||
        !Character->GetMesh() || !GetWorld() || GetWorld()->GetNetMode()==NM_DedicatedServer) { return false; }
    auto* Anim=Character->GetMesh()->GetAnimInstance();
    const auto* Instance=Anim ? Anim->GetMontageInstanceForID(InstanceID) : nullptr;
    if (!Instance || Instance->Montage!=Animation || !Instance->IsPlaying() || Instance->IsStopped()) { return false; }
    for (const auto& Output:DirectionalOutputs)
    { if (Output.NotifyToken==Token && Output.MontageInstanceID==InstanceID) { return false; } }
    auto& Output=DirectionalOutputs.AddDefaulted_GetRef();
    Output.NotifyToken=Token;Output.MontageInstanceID=InstanceID;
    Output.Direction=Direction.GetSafeNormal();Output.Offset=Offset;Output.bWorldSpaceDirection=bWorldSpaceDirection;
    Output.Motor=NewObject<UAscendWindMotorComponent>(Character,NAME_None,RF_Transient);
    Output.Motor->bEnabled=false;Output.Motor->Profile=MotorProfile;
    Character->AddInstanceComponent(Output.Motor);Output.Motor->RegisterComponent();
    UpdateDirectionalWinds();
    return true;
}

void UAscendCharacterWindComponent::RemoveDirectionalWind(int32 Index, bool bRelease)
{
    if (auto* Motor=DirectionalOutputs[Index].Motor.Get())
    {
     const float Duration=Motor->Profile ? FMath::Clamp(Motor->Profile->NotifyReleaseSeconds,0.f,2.f) : 0.f;
     if (bRelease && Duration>0 && Motor->bEnabled)
     {
      auto& Tail=ReleasedWinds.AddDefaulted_GetRef(); Tail.Motor=Motor;
      Tail.Duration=Duration; Tail.InitialStrength=Motor->StrengthScale;
     }
     else { Motor->bEnabled=false;GetOwner()->RemoveInstanceComponent(Motor);Motor->DestroyComponent(); }
    }
    DirectionalOutputs.RemoveAt(Index);
}

void UAscendCharacterWindComponent::EndDirectionalWind(const UAnimNotifyState* Token,int32 InstanceID)
{
    for (int32 Index=DirectionalOutputs.Num()-1;Index>=0;--Index)
    { if (DirectionalOutputs[Index].NotifyToken==Token && DirectionalOutputs[Index].MontageInstanceID==InstanceID) { RemoveDirectionalWind(Index,true); } }
}

void UAscendCharacterWindComponent::UpdateDirectionalWinds()
{
    auto* Character=Cast<AAscendCharacterBase>(GetOwner());
    auto* Anim=Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
    for (int32 Index=DirectionalOutputs.Num()-1;Index>=0;--Index)
    {
        auto& Output=DirectionalOutputs[Index];
        const auto* Instance=Anim ? Anim->GetMontageInstanceForID(Output.MontageInstanceID) : nullptr;
        if (!Character || Character->IsDead() || Character->IsStaggered() || !Instance || !Instance->IsPlaying() || Instance->IsStopped())
        { RemoveDirectionalWind(Index,Character && !Character->IsDead() && !Character->IsStaggered());continue; }
        const FVector Direction=Output.bWorldSpaceDirection ? Output.Direction : Character->GetActorQuat().RotateVector(Output.Direction);
        Output.Motor->SetWorldLocationAndRotation(Character->GetActorLocation()+Character->GetActorQuat().RotateVector(Output.Offset),Direction.Rotation());
        Output.Motor->bEnabled=true;
    }
    if (!DirectionalOutputs.IsEmpty())
    {
        if (auto* Registry=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
        { if (auto* Field=Registry->GetActiveField();Field && Field->Field) { Field->Field->AddTickPrerequisiteComponent(this); } }
    }
}

void UAscendCharacterWindComponent::TickReleasedWinds(float Dt)
{
 if (!FMath::IsFinite(Dt) || Dt<=0) return;
 for (int32 I=ReleasedWinds.Num()-1;I>=0;--I)
 {
  auto& Tail=ReleasedWinds[I]; Tail.Age+=Dt;
  if (!IsValid(Tail.Motor) || Tail.Age>=Tail.Duration)
  {
   if (IsValid(Tail.Motor)) { Tail.Motor->bEnabled=false;GetOwner()->RemoveInstanceComponent(Tail.Motor);Tail.Motor->DestroyComponent(); }
   ReleasedWinds.RemoveAt(I); continue;
  }
  const float T=FMath::Clamp(Tail.Age/Tail.Duration,0.f,1.f);
  // Time-based smoothstep lerp: independent of frame rate, fixed at the release pose.
  Tail.Motor->StrengthScale=FMath::Lerp(Tail.InitialStrength,0.f,T*T*(3.f-2.f*T));
 }
}
