#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "UI/AscendDamageNumberSubsystem.h"
#include "UI/AscendElementUIProfile.h"
#include "AscendGameplayTags.h"
#include <limits>

namespace
{
	struct FDamageNumberTestWorld
	{
		UWorld* World;
		FDamageNumberTestWorld()
		{
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			World = UWorld::CreateWorld(EWorldType::Game, false,
				MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("DamageNumberWorld")), GetTransientPackage());
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
		}
		~FDamageNumberTestWorld()
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDamageNumberHealthLossTest, "Ascend.UI.Elements.ResolvedHealthLoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendDamageNumberHealthLossTest::RunTest(const FString&)
{
	FDamageNumberTestWorld Scope;
	UWorld* World = Scope.World;
	auto* Display = World->GetSubsystem<UAscendDamageNumberSubsystem>();
	if (!TestNotNull(TEXT("Runtime damage subsystem exists"), Display)) { return false; }
	Display->SetUIProfile(NewObject<UAscendElementUIProfile>(Display));
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Source = World->SpawnActor<AAscendEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	auto* Target = World->SpawnActor<AAscendEnemyCharacter>(FVector(500.f, 0.f, 0.f), FRotator::ZeroRotator, Spawn);
	auto Prepare = [](AAscendEnemyCharacter* Character)
	{
		auto* ASC = Character->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(Character, Character);
		if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
		{
			ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Character));
		}
		Character->Elements->Profile = NewObject<UAscendElementProfile>(Character);
		Character->Elements->InitializeAbilitySystem(ASC);
		return ASC;
	};
	auto* SourceASC = Prepare(Source);
	auto* TargetASC = Prepare(Target);
	Source->DispatchBeginPlay();
	Target->DispatchBeginPlay();
	Source->Elements->SetElement(EAscendElement::Fire);
	Target->Elements->SetElement(EAscendElement::Earth);
	SourceASC->SetNumericAttributeBase(UAscendAttributeSet::GetDamageAttribute(), 10.f);
	TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
	auto Hit = [&](UClass* Effect, float BaseDamage, float Multiplier = 0.f, AActor* Causer = nullptr)
	{
		auto EffectContext = SourceASC->MakeEffectContext();
		if (Causer) { EffectContext.AddInstigator(Source, Causer); }
		auto Spec = SourceASC->MakeOutgoingSpec(Effect, 1.f, EffectContext);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, BaseDamage);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, Multiplier);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
	};
	UCharacterMovementComponent* SourceMovement = Source->GetCharacterMovement();
	const EMovementMode PreviousMovementMode = SourceMovement->MovementMode;
	const uint8 PreviousCustomMovementMode = SourceMovement->CustomMovementMode;
	SourceMovement->DisableMovement();
	Hit(UAscendMeleeDamageEffect::StaticClass(), 10.f, 1.f);
	// Health is stored as float. Subtracting 80.8 from 100 can yield 19.199996;
	// this is below UI precision and must not use IsNearlyEqual's 1e-8 default.
	constexpr float HealthPrecision = .001f;
	TestEqual(TEXT("One resolved hit publishes one number"), Display->GetPublishedDamageCount(), 1);
	TestTrue(FString::Printf(TEXT("Number equals actual HP loss after Earth (expected 19.2, actual %.6f)"), Display->GetLastDisplayedDamage()),
		FMath::IsNearlyEqual(Display->GetLastDisplayedDamage(), 19.2f, HealthPrecision));
	TestTrue(TEXT("Health remains determined by the existing damage rules"),
		FMath::IsNearlyEqual(TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 80.8f, HealthPrecision));
	TestEqual(TEXT("Color identifies source affinity, not defender Earth"), Display->GetLastDisplayedElement(), EAscendElement::Fire);
	TestTrue(TEXT("Damage UI leaves disabled attacker movement disabled"), SourceMovement->MovementMode == MOVE_None);
	SourceMovement->SetMovementMode(PreviousMovementMode, PreviousCustomMovementMode);
	Source->Elements->SetElement(EAscendElement::Water);
	AActor* Projectile = World->SpawnActor<AActor>();
	Hit(UAscendRangedDamageEffect::StaticClass(), 10.f, 0.f, Projectile);
	TestEqual(TEXT("Ranged effect publishes exactly one number"), Display->GetPublishedDamageCount(), 2);
	TestEqual(TEXT("A projectile uses its GAS instigator's affinity"), Display->GetLastDisplayedElement(), EAscendElement::Water);
	TestTrue(FString::Printf(TEXT("Ranged number uses post-mitigation loss (expected 8, actual %.6f)"), Display->GetLastDisplayedDamage()),
		FMath::IsNearlyEqual(Display->GetLastDisplayedDamage(), 8.f, HealthPrecision));
	Hit(UAscendMeleeDamageEffect::StaticClass(), 0.f);
	Hit(UAscendMeleeDamageEffect::StaticClass(), -10.f);
	TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
	TestEqual(TEXT("Zero, rejected negative damage and healing publish nothing"), Display->GetPublishedDamageCount(), 2);
	Source->Elements->SetElement(EAscendElement::None);
	TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 3.f);
	const FVector FinalAnchor = Target->GetActorLocation() + FVector(0.f, 0.f, 90.f);
	Hit(UAscendMeleeDamageEffect::StaticClass(), 1000.f);
	TestEqual(TEXT("Overkill reports only remaining health"), Display->GetLastDisplayedDamage(), 3.f);
	TestEqual(TEXT("Neutral remains neutral instead of inventing an element"), Display->GetLastDisplayedElement(), EAscendElement::None);
	TestTrue(TEXT("Original death pipeline still runs"), Target->IsDead());
	TestEqual(TEXT("Death hit publishes once"), Display->GetPublishedDamageCount(), 3);
	Hit(UAscendRangedDamageEffect::StaticClass(), 10.f);
	TestEqual(TEXT("A dead target cannot publish additional damage"), Display->GetPublishedDamageCount(), 3);
	Target->Destroy();
	TestTrue(TEXT("Killing blow retains its fixed anchor after actor destruction"), Display->GetLastDisplayedAnchor().Equals(FinalAnchor));
	TestEqual(TEXT("Destroying the victim does not delete the killing number"), Display->GetActiveDamageNumberCount(), 3);
	Display->Tick(.9f);
	TestEqual(TEXT("Numbers clean up without needing a live victim"), Display->GetActiveDamageNumberCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDamageNumberBoundsTest, "Ascend.UI.Elements.DamageLifecycleAndBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendDamageNumberBoundsTest::RunTest(const FString&)
{
	FDamageNumberTestWorld Scope;
	auto* Display = Scope.World->GetSubsystem<UAscendDamageNumberSubsystem>();
	if (!TestNotNull(TEXT("Runtime damage subsystem exists"), Display)) { return false; }
	auto* Profile = NewObject<UAscendElementUIProfile>(Display);
	Profile->MaxDamageNumbers = 5;
	Display->SetUIProfile(Profile);
	const float NaN = std::numeric_limits<float>::quiet_NaN();
	Display->ReportResolvedDamage(0.f, EAscendElement::Fire, FVector::ZeroVector);
	Display->ReportResolvedDamage(-1.f, EAscendElement::Fire, FVector::ZeroVector);
	Display->ReportResolvedDamage(NaN, EAscendElement::Fire, FVector::ZeroVector);
	Display->ReportResolvedDamage(std::numeric_limits<float>::infinity(), EAscendElement::Fire, FVector::ZeroVector);
	FVector InvalidAnchor = FVector::ZeroVector;
	InvalidAnchor.X = NaN;
	Display->ReportResolvedDamage(1.f, EAscendElement::Fire, InvalidAnchor);
	TestEqual(TEXT("Nonpositive/nonfinite damage and invalid positions are rejected"), Display->GetPublishedDamageCount(), 0);
	for (int32 Index = 1; Index <= 20; ++Index)
	{
		Display->ReportResolvedDamage(static_cast<float>(Index), EAscendElement::Wind, FVector::ZeroVector);
	}
	TestEqual(TEXT("Rapid hits cannot exceed the DA pool limit"), Display->GetActiveDamageNumberCount(), 5);
	TestEqual(TEXT("Overflow removes the oldest number, retaining the latest"), Display->GetNumbers()[0].Damage, 16.f);
	TestEqual(TEXT("All accepted hits remain individually counted"), Display->GetPublishedDamageCount(), 20);
	const FAscendDamageNumber& First = Display->GetNumbers()[0];
	TestTrue(TEXT("Fresh number starts enlarged"), First.GetScale() > 1.f);
	TestEqual(TEXT("Fresh number is opaque"), First.GetOpacity(), 1.f);
	Display->Tick(-1.f);
	Display->Tick(NaN);
	TestEqual(TEXT("Invalid delta cannot age or rewind feedback"), Display->GetNumbers()[0].Age, 0.f);
	Display->Tick(.7f);
	TestTrue(TEXT("Number rises during its finite lifetime"), Display->GetNumbers()[0].GetOffset().Y < 0.f);
	TestTrue(TEXT("Number fades before expiry"), Display->GetNumbers()[0].GetOpacity() < 1.f);
	TestEqual(TEXT("Pop settles to one without a late rebound"), Display->GetNumbers()[0].GetScale(), 1.f);
	Display->Tick(.2f);
	TestEqual(TEXT("Expired entries are removed"), Display->GetActiveDamageNumberCount(), 0);
	Profile->MaxDamageNumbers = -20;
	Profile->DamageLifetime = -5.f;
	Profile->DamageRise = -1.f;
	Profile->DamageDrift = NaN;
	Profile->DamagePopScale = 100.f;
	Display->SetUIProfile(Profile);
	Display->ReportResolvedDamage(.125f, static_cast<EAscendElement>(255), FVector::ZeroVector);
	Display->ReportResolvedDamage(.125f, static_cast<EAscendElement>(255), FVector::ZeroVector);
	TestEqual(TEXT("Invalid pool tuning still has a bounded slot"), Display->GetActiveDamageNumberCount(), 1);
	TestEqual(TEXT("Invalid element resolves to neutral"), Display->GetLastDisplayedElement(), EAscendElement::None);
	TestEqual(TEXT("Sub-unit damage is retained, never rounded into zero in the model"), Display->GetLastDisplayedDamage(), .125f);
	TestEqual(TEXT("Invalid rise is clamped"), Display->GetNumbers()[0].Rise, 0.f);
	TestEqual(TEXT("Nonfinite drift uses the safe default"), Display->GetNumbers()[0].Drift, 28.f);
	TestEqual(TEXT("Pop scale is bounded"), Display->GetNumbers()[0].PopScale, 2.f);
	Display->Tick(.2f);
	TestEqual(TEXT("Negative lifetime tuning cannot leak an entry"), Display->GetActiveDamageNumberCount(), 0);
	return true;
}
#endif
