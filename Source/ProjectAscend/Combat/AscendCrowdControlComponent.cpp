#include "Combat/AscendCrowdControlComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/RootMotionSource.h"

UAscendCrowdControlComponent::UAscendCrowdControlComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
}

void UAscendCrowdControlComponent::ApplyStagger(float Duration, FVector Velocity, UAnimMontage* Montage)
{
	auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
	if (!Hero || !Hero->HasAuthority() || Hero->IsDead() || Duration <= 0.f) { return; }
	ExpiresAt = FMath::Max(ExpiresAt, GetWorld()->GetTimeSeconds() + FMath::Clamp(Duration, .01f, 10.f));
	bStaggered = true;
	MulticastStagger(Velocity, Montage);
	Hero->ForceNetUpdate();
}

void UAscendCrowdControlComponent::MulticastStagger_Implementation(FVector Velocity, UAnimMontage* Montage)
{
	auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
	if (!Hero || Hero->IsDead()) { return; }
	bStaggered = true;
	bLocallyApplied = true;
	Hero->InterruptCombatForStagger();
	if (auto* PC = Cast<AAscendPlayerController>(Hero->GetController())) { PC->ClearCombatInputForStagger(); }
	if (auto* ASC = Cast<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent()))
	{
		ASC->ClearAbilityInput();
		ASC->CancelAbilities();
	}
	auto* Move = Hero->GetCharacterMovement();
	Move->RemoveRootMotionSource(TEXT("GamepadDodge"));
	Move->StopMovementImmediately();
	Hero->ConsumeMovementInputVector();
	// Launch remains physical while acceleration is blocked; do not disable movement.
	if (!Velocity.IsNearlyZero()) { Hero->LaunchCharacter(Velocity, true, true); }
	if (auto* Anim = Hero->GetMesh()->GetAnimInstance())
	{
		Anim->StopAllMontages(.1f);
		Reaction = Montage;
		if (!Reaction && Hero->MeleeCombat && Hero->MeleeCombat->Profile) { Reaction = Hero->MeleeCombat->Profile->HitFrontMontage; }
		if (Reaction && Hero->GetMesh()->GetSkeletalMeshAsset() && Reaction->GetSkeleton() == Hero->GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() && Anim->Montage_Play(Reaction) > 0.f)
		{
			const auto* Instance = Anim->GetActiveInstanceForMontage(Reaction);
			ReactionInstance = Instance ? Instance->GetInstanceID() : INDEX_NONE;
		}
	}
}

void UAscendCrowdControlComponent::OnRepStaggered()
{
	if (bStaggered) { if (!bLocallyApplied) { MulticastStagger_Implementation(FVector::ZeroVector, nullptr); } }
	else if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()))
	{
		if (auto* Anim = Hero->GetMesh()->GetAnimInstance())
		{
			const auto* Instance = Reaction ? Anim->GetActiveInstanceForMontage(Reaction) : nullptr;
			if (Instance && Instance->GetInstanceID() == ReactionInstance) { Anim->Montage_Stop(.15f, Reaction); }
		}
		Reaction = nullptr; ReactionInstance = INDEX_NONE; bLocallyApplied = false;
	}
}

void UAscendCrowdControlComponent::ApplyWaterBubble(float Seconds, float Height, UMaterialInterface* Material)
{
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    if (!Hero || !Hero->HasAuthority() || Hero->IsDead()) return;
    auto* Move = Hero->GetCharacterMovement();
    ApplyStagger(Seconds, FVector::ZeroVector);
    if (!WaterBubble)
    {
        WaterBubble = NewObject<UStaticMeshComponent>(Hero, NAME_None);
        WaterBubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        WaterBubble->SetCanEverAffectNavigation(false);
        WaterBubble->SetCastShadow(false);
        WaterBubble->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        WaterBubble->SetMaterial(0,Material);
        WaterBubble->SetupAttachment(Hero->GetRootComponent());
        WaterBubble->SetWorldScale3D(FVector(Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / 46.f));
        WaterBubble->RegisterComponent();
        Move->SetMovementMode(MOVE_Falling);
    }
    Move->RemoveRootMotionSource(TEXT("WaveSkipBubble"));
    auto Lift = MakeShared<FRootMotionSource_ConstantForce>();
    Lift->InstanceName = TEXT("WaveSkipBubble");
    Lift->Priority = 900;
    Lift->AccumulateMode = ERootMotionAccumulateMode::Override;
    Lift->Duration = Seconds;
    Lift->Force = FVector::UpVector * (Height/Seconds);
    Lift->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
    Lift->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
    Move->ApplyRootMotionSource(Lift);
    BubbleExpiresAt = GetWorld()->GetTimeSeconds() + Seconds;
}

float UAscendCrowdControlComponent::GetMirageSpeedScale() const
{
    return GetWorld() && GetWorld()->GetTimeSeconds() < MirageSlowUntil ? MirageScale : 1.f;
}

void UAscendCrowdControlComponent::ApplyMirageSlow(float Scale, float Duration)
{
    MirageScale = FMath::Min(GetMirageSpeedScale(), Scale);
    MirageSlowUntil = FMath::Max(MirageSlowUntil, GetWorld()->GetTimeSeconds()+Duration);
}

void UAscendCrowdControlComponent::ClearWaterBubble()
{
    if (!WaterBubble) return;
    if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()))
        Hero->GetCharacterMovement()->RemoveRootMotionSource(TEXT("WaveSkipBubble"));
    WaterBubble->DestroyComponent();
    WaterBubble = nullptr;
}

void UAscendCrowdControlComponent::ClearStagger()
{
	if (!GetOwner()->HasAuthority()) { return; }
	ClearWaterBubble();
	bStaggered = false; ExpiresAt = 0.; OnRepStaggered(); GetOwner()->ForceNetUpdate();
}

void UAscendCrowdControlComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Dt, Type, Tick);
	const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
	if (WaterBubble && (!Hero || Hero->IsDead() || GetWorld()->GetTimeSeconds() >= BubbleExpiresAt)) ClearWaterBubble();
	if (bStaggered && GetOwner()->HasAuthority() && (!Hero || Hero->IsDead() || GetWorld()->GetTimeSeconds() >= ExpiresAt)) { ClearStagger(); }
}

void UAscendCrowdControlComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(UAscendCrowdControlComponent, bStaggered);
}

void UAscendCrowdControlComponent::MulticastFeedback_Implementation(FAscendFeedbackImpulse Impulse, FVector Direction)
{
	if (auto* Hero = Cast<AAscendCharacterBase>(GetOwner()); Hero && !Hero->IsDead() && Hero->CombatFeedback)
	{ Hero->CombatFeedback->PlayImpulse(Impulse,Direction,1.f,TEXT("DragonRoar")); }
}
