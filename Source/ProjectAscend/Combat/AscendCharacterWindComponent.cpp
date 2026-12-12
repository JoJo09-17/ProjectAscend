#include "Combat/AscendCharacterWindComponent.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Combat/AscendCharacterWindProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Environment/AscendEnvironmentSubsystem.h"

UAscendCharacterWindComponent::UAscendCharacterWindComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UAscendCharacterWindComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(GetOwner()))
		if (Character->GetMesh()) AddTickPrerequisiteComponent(Character->GetMesh());
}

bool UAscendCharacterWindComponent::BeginWind(const UAnimNotifyState* Token, const UAnimSequenceBase* Animation,
	int32 MontageInstanceID, UAscendWindMotorProfile* MotorOverride)
{
	const AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(GetOwner());
	if (!Token || !Profile || !Character || Character->IsDead() || Character->IsStaggered() ||
		!Character->GetMesh() || !Character->GetWorld() || Character->GetWorld()->GetNetMode() == NM_DedicatedServer) return false;
	UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance();
	const FAnimMontageInstance* Instance = Anim ? Anim->GetMontageInstanceForID(MontageInstanceID) : nullptr;
	if (!Instance || Instance->Montage != Animation || !Instance->IsPlaying() || Instance->IsStopped()) return false;
	for (const FAscendActiveWindOutput& Output : ActiveOutputs)
		if (Output.NotifyToken == Token && Output.MontageInstanceID == MontageInstanceID) return false;
	FAscendActiveWindOutput& Output = ActiveOutputs.AddDefaulted_GetRef();
	Output.Profile = MotorOverride;
	Output.NotifyToken = Token;
	Output.MontageInstanceID = MontageInstanceID;
	return true;
}

void UAscendCharacterWindComponent::EndWind(const UAnimNotifyState* Token, int32 MontageInstanceID)
{
	for (int32 Index = ActiveOutputs.Num() - 1; Index >= 0; --Index)
		if (ActiveOutputs[Index].NotifyToken == Token && ActiveOutputs[Index].MontageInstanceID == MontageInstanceID)
			ActiveOutputs.RemoveAt(Index);
}

void UAscendCharacterWindComponent::ClearWindWindows()
{
	for (int32 Index=DirectionalOutputs.Num()-1;Index>=0;--Index) { RemoveDirectionalWind(Index,true); }
	ActiveOutputs.Reset();
}

void UAscendCharacterWindComponent::StopAllWind()
{
	for (int32 I=DirectionalOutputs.Num()-1;I>=0;--I) RemoveDirectionalWind(I);
    ActiveOutputs.Reset();
    for (auto& Tail:ReleasedWinds) if (IsValid(Tail.Motor))
    { Tail.Motor->bEnabled=false;GetOwner()->RemoveInstanceComponent(Tail.Motor);Tail.Motor->DestroyComponent(); }
    ReleasedWinds.Reset();
	bHasOwnerPosition = false;
	for (FAscendWindMotionState& State : MotionStates)
	{
		State.bHasPreviousPosition = false;
		State.Velocity = FVector::ZeroVector;
		if (State.Motor) State.Motor->bEnabled = false;
	}
}

FVector UAscendCharacterWindComponent::GetMotionSampleVelocity(int32 Index) const
{
	return MotionStates.IsValidIndex(Index) ? MotionStates[Index].Velocity : FVector::ZeroVector;
}

void UAscendCharacterWindComponent::DestroyMotionSources()
{
	for (FAscendWindMotionState& State : MotionStates)
		if (State.Motor) State.Motor->DestroyComponent();
	MotionStates.Reset();
	SampledProfile = nullptr;
	bHasOwnerPosition = false;
}

void UAscendCharacterWindComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime, TickType, Tick);
	AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(GetOwner());
	if (!Character || !Character->GetMesh() || !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) return;
	USkeletalMeshComponent* Mesh = Character->GetMesh();
	if (Character->IsDead())
	{
		StopAllWind();
		DestroyMotionSources();
		return;
	}
    TickReleasedWinds(DeltaTime);
	// Authored directional windows also work without a skeletal-motion profile.
	UpdateDirectionalWinds();
	if (!Profile || !Profile->bEnabled)
	{
		ActiveOutputs.Reset();
		DestroyMotionSources();
		ApplyWindElements(DeltaTime);
		return;
	}
	if (SampledProfile != Profile || MotionStates.Num() != Profile->MotionSources.Num())
	{
		DestroyMotionSources();
		SampledProfile = Profile;
		for (int32 Index = 0; Index < Profile->MotionSources.Num(); ++Index)
		{
			FAscendWindMotionState& State = MotionStates.AddDefaulted_GetRef();
			State.Motor = NewObject<UAscendWindMotorComponent>(Character, NAME_None, RF_Transient);
			State.Motor->bEnabled = false;
			Character->AddInstanceComponent(State.Motor);
			State.Motor->RegisterComponent();
		}
	}
	// Persistent sources are allocated independently of montage/notify lifetime.
	// Inject after the current skeletal pose has finished evaluating.
	if (UAscendWindWorldSubsystem* Registry = GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
		if (AAscendWindFieldActor* Field = Registry->GetActiveField())
			if (Field->Field) Field->Field->AddTickPrerequisiteComponent(this);
	UAnimInstance* Anim = Mesh->GetAnimInstance();
	for (int32 Index = ActiveOutputs.Num() - 1; Index >= 0; --Index)
	{
		const FAnimMontageInstance* Instance = Anim ? Anim->GetMontageInstanceForID(ActiveOutputs[Index].MontageInstanceID) : nullptr;
		if (Character->IsStaggered() || !Instance || !Instance->IsPlaying() || Instance->IsStopped()) ActiveOutputs.RemoveAt(Index);
	}
	UAscendWindMotorProfile* Response = Profile->DefaultMotor;
	const auto* Melee = Character->MeleeCombat.Get();
	const bool bCombatActive = !ActiveOutputs.IsEmpty() || !DirectionalOutputs.IsEmpty() ||
		(Melee && (Melee->IsAttacking() || Melee->IsPrimaryMeleeSkillActive()));
	if (Character->IsStaggered())
	{
		bHasOwnerPosition = false;
		for (FAscendWindMotionState& State : MotionStates)
		{
			State.Motor->bEnabled = false;
			State.bHasPreviousPosition = false;
			State.Velocity = FVector::ZeroVector;
		}
		return;
	}
	const bool bSampleMotion = !Profile->bCombatOnly || bCombatActive;
	// Latest valid window wins; overlapping notifies never duplicate injection.
	for (int32 Index = ActiveOutputs.Num() - 1; Index >= 0; --Index)
		if (ActiveOutputs[Index].Profile) { Response = ActiveOutputs[Index].Profile; break; }
	const FVector OwnerPosition = Character->GetActorLocation();
	const bool bReset = !bHasOwnerPosition || DeltaTime <= SMALL_NUMBER || DeltaTime > Profile->MaximumSampleDeltaTime ||
		FVector::DistSquared(OwnerPosition, PreviousOwnerPosition) > FMath::Square(Profile->TeleportResetDistance);
	PreviousOwnerPosition = OwnerPosition;
	bHasOwnerPosition = true;
	for (int32 Index = 0; Index < MotionStates.Num(); ++Index)
	{
		FAscendWindMotionState& State = MotionStates[Index];
		const FAscendWindMotionSource& Source = Profile->MotionSources[Index];
		State.Motor->Profile = Response;
		State.Motor->StrengthScale = FMath::Max(0.f, Profile->StrengthScale) * FMath::Max(0.f, Source.VelocityScale);
		State.Motor->MotionRadiusScale = FMath::Max(.01f, Source.RadiusScale);
		USceneComponent* Weapon = Source.bUseWeaponTransform && Character->MeleeCombat
			? Character->MeleeCombat->GetWeaponVisual() : nullptr;
		if (Source.bUseWeaponTransform ? (!IsValid(Weapon) || !Weapon->IsVisible()) : !Mesh->DoesSocketExist(Source.Bone))
		{
			State.Motor->bEnabled = false;
			State.bHasPreviousPosition = false;
			State.Velocity = FVector::ZeroVector;
			continue;
		}
		const FTransform BoneTransform = Source.bUseWeaponTransform ? Weapon->GetComponentTransform() : Mesh->GetSocketTransform(Source.Bone);
		const FVector Position = BoneTransform.TransformPosition(Source.LocalOffset);
		FVector TargetVelocity = bSampleMotion && !bReset && State.bHasPreviousPosition
			? ((Position - State.PreviousPosition) / DeltaTime).GetClampedToMaxSize(Profile->MaximumSpeed) : FVector::ZeroVector;
		const float Speed = TargetVelocity.Size();
		if (Speed <= Profile->MinimumSpeed) TargetVelocity = FVector::ZeroVector;
		else if (Profile->MinimumSpeedBlendRange > SMALL_NUMBER)
		{
			const float T = FMath::Clamp((Speed - Profile->MinimumSpeed) / Profile->MinimumSpeedBlendRange, 0.f, 1.f);
			TargetVelocity *= T * T * (3.f - 2.f * T);
		}
		const float SmoothingRate = TargetVelocity.IsNearlyZero()
			? FMath::Max(.1f, Profile->VelocityReleaseRate) : Profile->VelocitySmoothingRate;
		State.Motor->MotionResponseScale = bReset ? 0.f : TargetVelocity.IsNearlyZero()
			? State.Motor->MotionResponseScale * FMath::Exp(-SmoothingRate * DeltaTime) : 1.f;
		State.Velocity = bReset ? FVector::ZeroVector :
			(SmoothingRate > 0.f
				? FMath::Lerp(State.Velocity, TargetVelocity, 1.f - FMath::Exp(-SmoothingRate * DeltaTime))
				: TargetVelocity);
		// Stop the negligible release tail rather than keeping a motor alive indefinitely.
		if (TargetVelocity.IsNearlyZero() && State.Velocity.SizeSquared() < 1.f) State.Velocity = FVector::ZeroVector;
		// A combat release stays at its last injection location; walking after an attack
		// must not carry the tail along or sweep a new wind trail through the scene.
		if (bSampleMotion || bReset) State.Motor->SetWorldLocationAndRotation(Position, BoneTransform.GetRotation());
		State.Motor->SetMotionSample(!bSampleMotion ? State.Motor->GetComponentLocation() :
			(bReset || !State.bHasPreviousPosition ? Position : State.PreviousPosition), State.Velocity);
		State.Motor->bEnabled = Response && !State.Velocity.IsNearlyZero();
		State.PreviousPosition = Position;
		State.bHasPreviousPosition = bSampleMotion;
	}
	ApplyWindElements(DeltaTime);
}

void UAscendCharacterWindComponent::ApplyWindElements(float DeltaTime)
{
    if (!GetOwner()->HasAuthority() || DeltaTime <= 0.f) return;
    auto* Elements = GetOwner()->FindComponentByClass<UAscendElementComponent>();
    auto* Environment = GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>();
    if (!Elements || !Environment || (Elements->GetElement() != EAscendElement::Fire && Elements->GetElement() != EAscendElement::Water)) return;
    const auto* Character = Cast<AAscendCharacterBase>(GetOwner());
    if (const auto* Build = GetOwner()->FindComponentByClass<UAscendBuildComponent>(); Build && !Build->CanApplySceneElementToEnvironment()) { return; }
    const auto* Melee = Character ? Character->MeleeCombat.Get() : nullptr;
    const bool bCombat = !ActiveOutputs.IsEmpty() || !DirectionalOutputs.IsEmpty() ||
        (Melee && (Melee->IsAttacking() || Melee->IsPrimaryMeleeSkillActive()));
    if (!bCombat) return; // Idle motion and released wind do not ignite new ground.
    TArray<FAscendWindMotorGPU> Motors;
    auto Add = [&](UAscendWindMotorComponent* Motor)
    {
        FAscendWindMotorGPU Data;
        if (Motor && Motor->BuildGPUData(Data, GetWorld()->GetTimeSeconds(), DeltaTime)) Motors.Add(Data);
    };
    for (const auto& State : MotionStates) if (State.bHasPreviousPosition) Add(State.Motor);
    for (const auto& State : DirectionalOutputs) Add(State.Motor);
    Environment->ApplyElementWind(Motors, Elements->GetElement(), FMath::Min(DeltaTime, .1f));
}

void UAscendCharacterWindComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopAllWind();
	DestroyMotionSources();
	Super::EndPlay(Reason);
}
