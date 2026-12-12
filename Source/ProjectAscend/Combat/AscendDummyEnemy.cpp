#include "Combat/AscendDummyEnemy.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Energy/AscendEnergyComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AAscendDummyEnemy::AAscendDummyEnemy()
{
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;
	// A passive target still needs gravity, collision and the normal reaction root motion.
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
	Energy->bDropsEnergyOnDeath = false;
}

void AAscendDummyEnemy::SpawnDefaultController()
{
	// Also blocks the base enemy's legacy "missing AI controller" repair at BeginPlay.
}

UAnimMontage* AAscendDummyEnemy::SelectHitReaction(const FVector& SourceLocation) const
{
	return DummyProfile && DummyProfile->HitMontage
		? DummyProfile->HitMontage.Get()
		: Super::SelectHitReaction(SourceLocation);
}

void AAscendDummyEnemy::InitializeGAS()
{
	Super::InitializeGAS();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!HasAuthority() || !ASC || bDummyInitialized) { return; }
	if (!ASC->GetSet<UAscendAttributeSet>())
	{
		ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(this));
	}
	bDummyInitialized = true;
	const auto* Settings = DummyProfile ? DummyProfile.Get() : GetDefault<UAscendDummyProfile>();
	const float Health = FMath::Max(Settings->MaxHealth, 1.f);
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), Health);
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), Health);
	// Subscribe after initialization: spawning/possession never grants test pickups.
	HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UAscendAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ThisClass::OnDummyHealthChanged);
}

void AAscendDummyEnemy::OnDummyHealthChanged(const FOnAttributeChangeData& Data)
{
	if (!HasAuthority() || IsDead() || Data.OldValue <= Data.NewValue || Data.OldValue <= 0.f) { return; }
	// Observe final Health, not the requested damage: overkill and healing cannot inflate rewards.
	DamageTowardNextOrb += FMath::Max(0.f, Data.OldValue - FMath::Max(Data.NewValue, 0.f));
	const auto* Settings = DummyProfile ? DummyProfile.Get() : GetDefault<UAscendDummyProfile>();
	const double Threshold = FMath::Max(Settings->DamagePerOrb, 1.f);
	while (DamageTowardNextOrb >= Threshold)
	{
		if (!Energy || !Energy->DropSingleEnergyOrb()) { break; }
		DamageTowardNextOrb -= Threshold;
		++DroppedOrbCount;
	}
}

void AAscendDummyEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UAscendAttributeSet::GetHealthAttribute()).Remove(HealthChangedHandle);
	}
	Super::EndPlay(Reason);
}
