#include "Combat/AscendDirectionalWindNotifyState.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "Components/SkeletalMeshComponent.h"

UAscendDirectionalWindNotifyState::UAscendDirectionalWindNotifyState() { bIsNativeBranchingPoint=true; }

void UAscendDirectionalWindNotifyState::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner=Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (auto* Wind=Owner ? Owner->FindComponentByClass<UAscendCharacterWindComponent>() : nullptr)
    { Wind->BeginDirectionalWind(this,Payload.SequenceAsset,Payload.MontageInstanceID,MotorProfile,Direction,Offset,bWorldSpaceDirection); }
}

void UAscendDirectionalWindNotifyState::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
    auto* Owner=Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
    if (auto* Wind=Owner ? Owner->FindComponentByClass<UAscendCharacterWindComponent>() : nullptr)
    { Wind->EndDirectionalWind(this,Payload.MontageInstanceID); }
}
