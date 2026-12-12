#include "Combat/AscendWindOutputNotifyState.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "AscendWindMotorProfile.h"
#include "Components/SkeletalMeshComponent.h"

UAscendWindOutputNotifyState::UAscendWindOutputNotifyState() { bIsNativeBranchingPoint = true; }

FString UAscendWindOutputNotifyState::GetNotifyName_Implementation() const
{
	return MotorProfile ? FString::Printf(TEXT("Wind: %s"), *MotorProfile->GetName()) : TEXT("Wind: Character Default");
}

void UAscendWindOutputNotifyState::BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload)
{
	AActor* Owner = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
	if (UAscendCharacterWindComponent* Wind = Owner ? Owner->FindComponentByClass<UAscendCharacterWindComponent>() : nullptr)
		Wind->BeginWind(this, Payload.SequenceAsset, Payload.MontageInstanceID, MotorProfile);
}

void UAscendWindOutputNotifyState::BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload)
{
	AActor* Owner = Payload.SkelMeshComponent ? Payload.SkelMeshComponent->GetOwner() : nullptr;
	if (UAscendCharacterWindComponent* Wind = Owner ? Owner->FindComponentByClass<UAscendCharacterWindComponent>() : nullptr)
		Wind->EndWind(this, Payload.MontageInstanceID);
}
