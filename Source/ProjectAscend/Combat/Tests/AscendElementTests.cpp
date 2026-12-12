#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AscendGameplayTags.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementFoundationTest, "Ascend.Combat.Elements.Foundation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendElementFoundationTest::RunTest(const FString&)
{
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false,
		MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("ElementWorld")), GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto Prepare = [&](AAscendCharacterBase* Character)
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
	auto* Source = World->SpawnActor<AAscendEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	auto* Target = World->SpawnActor<AAscendEnemyCharacter>(FVector(500,0,0), FRotator::ZeroRotator, Spawn);
	auto* SourceASC = Prepare(Source);
	auto* TargetASC = Prepare(Target);
	Source->DispatchBeginPlay();
	Target->DispatchBeginPlay();
	auto* Elements = Source->Elements.Get();
	TestEqual(TEXT("Unconfigured enemy is neutral"), Elements->GetElement(), EAscendElement::None);
	TestEqual(TEXT("Neutral has no attack bonus"), Elements->GetAttackMultiplier(), 1.f);
	TestFalse(TEXT("Invalid enum rejected"), Elements->SetElement(static_cast<EAscendElement>(255)));
	SourceASC->SetNumericAttributeBase(UAscendAttributeSet::GetAttackSpeedAttribute(), 1.3f);
	TestTrue(TEXT("Wind can be selected"), Elements->SetElement(EAscendElement::Wind));
	TestTrue(TEXT("Wind multiplies authored speed"), FMath::IsNearlyEqual(Source->GetCombatAttackSpeed(), 1.43f, .001f));
	Elements->InitializeAbilitySystem(SourceASC);
	Elements->SetElement(EAscendElement::Wind);
	TestTrue(TEXT("Repeated init and selection never stack"), FMath::IsNearlyEqual(Source->GetCombatAttackSpeed(), 1.43f, .001f));
	TestEqual(TEXT("First selection grants ten affinity"), Elements->GetAffinity(EAscendElement::Wind), 10.f);
	Elements->SetAffinity(EAscendElement::Wind, 250.f);
	TestEqual(TEXT("Affinity caps at 100 percent"), Elements->GetAffinity(EAscendElement::Wind), 100.f);
	TestTrue(TEXT("100 wind doubles base attack speed"), FMath::IsNearlyEqual(Source->GetCombatAttackSpeed(), 2.6f, .001f));
	Elements->SetAffinity(EAscendElement::Wind, 10.f);
	SourceASC->SetNumericAttributeBase(UAscendAttributeSet::GetAttackSpeedAttribute(), 1.6f);
	TestTrue(TEXT("Active wind scales newly authored base without re-selection"), FMath::IsNearlyEqual(Source->GetCombatAttackSpeed(), 1.76f, .001f));
	Elements->SetElement(EAscendElement::None);
	TestTrue(TEXT("Removing element preserves externally changed base"), FMath::IsNearlyEqual(Source->GetCombatAttackSpeed(), 1.6f));
	SourceASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 60.f);
	Elements->SetElement(EAscendElement::Water);
	TestTrue(TEXT("Water raises elemental capacity"), FMath::IsNearlyEqual(SourceASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute()), 110.f, .001f));
	TestEqual(TEXT("Water does not grant energy"), SourceASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 60.f);
	SourceASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 105.f);
	Elements->SetElementProfile(Elements->Profile);
	TestEqual(TEXT("Refreshing water preserves valid energy above original cap"), SourceASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 105.f);
	Elements->SetElement(EAscendElement::None);
	TestEqual(TEXT("Removing water clamps excess energy"), SourceASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 100.f);
	for (int32 I=0; I<5; ++I) { Elements->SetElement(EAscendElement::Water); Elements->SetElement(EAscendElement::None); }
	TestEqual(TEXT("Repeated switching cannot refill beyond cap"), SourceASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 100.f);
	Elements->SetElement(EAscendElement::Thunder);
	auto* Movement = Source->GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Walking);
	Movement->MaxWalkSpeed = 600.f;
	TestTrue(TEXT("Thunder affects real speed cap"), FMath::IsNearlyEqual(Movement->GetMaxSpeed(), 660.f, .001f));
	TestEqual(TEXT("Thunder does not overwrite authored speed"), Movement->MaxWalkSpeed, 600.f);
	Movement->DisableMovement();
	TestEqual(TEXT("Disabled movement remains disabled"), Movement->GetMaxSpeed(), 0.f);
	Movement->SetMovementMode(MOVE_Walking);
	Source->MeleeCombat->LockAttackMovement();
	TestFalse(TEXT("Cannot change affinity during a locked attack"), Elements->SetElement(EAscendElement::Fire));
	TestTrue(TEXT("Rejected selection preserves lock"), Source->MeleeCombat->IsAttackMovementLocked());
	Source->MeleeCombat->UnlockAttackMovement();
	Source->CrowdControl->ApplyStagger(.5f, FVector::ZeroVector);
	TestFalse(TEXT("Stagger blocks affinity changes"), Elements->SetElement(EAscendElement::Fire));
	TestTrue(TEXT("Rejected selection leaves stagger intact"), Source->IsStaggered());
	Source->CrowdControl->ClearStagger();
	Elements->SetElement(EAscendElement::Fire);
	Target->Elements->SetElement(EAscendElement::Earth);
	SourceASC->SetNumericAttributeBase(UAscendAttributeSet::GetDamageAttribute(), 10.f);
	auto Hit = [&](UClass* Effect)
	{
		TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
		auto Spec = SourceASC->MakeOutgoingSpec(Effect, 1.f, SourceASC->MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, 10.f);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, 1.f);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
		TestTrue(TEXT("Fire scales entire hit and Earth mitigates once"),
			FMath::IsNearlyEqual(TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 80.f, .001f));
	};
	Hit(UAscendMeleeDamageEffect::StaticClass());
	Hit(UAscendRangedDamageEffect::StaticClass());
	Elements->SetAffinity(EAscendElement::Fire,100.f);
	TestEqual(TEXT("100 fire doubles attack"), Elements->GetAttackMultiplier(),2.f);
	Elements->SetAffinity(EAscendElement::Fire,-5.f);
	TestEqual(TEXT("Affinity cannot become negative"), Elements->GetAffinity(EAscendElement::Fire),0.f);
	Elements->SetAffinity(EAscendElement::Fire,35.f);
	Elements->SetElement(EAscendElement::None);
	Elements->SetElement(EAscendElement::Fire);
	TestEqual(TEXT("Returning to a learned element preserves affinity"), Elements->GetAffinity(EAscendElement::Fire),35.f);
	Elements->SetElement(EAscendElement::None);
	Target->Elements->SetElement(EAscendElement::None);
	auto* Hero = World->SpawnActor<AAscendPlayerCharacter>(FVector(1000,0,0), FRotator::ZeroRotator, Spawn);
	Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
	Hero->Elements->InitialElement = EAscendElement::Fire;
	Prepare(Hero);
	TestEqual(TEXT("Player always starts neutral despite authored enemy-style default"), Hero->Elements->GetElement(), EAscendElement::None);
	auto* Configured = World->SpawnActor<AAscendEnemyCharacter>(FVector(1500,0,0), FRotator::ZeroRotator, Spawn);
	Configured->Elements->InitialElement = EAscendElement::Earth;
	Prepare(Configured);
	TestEqual(TEXT("Enemy initial affinity is configurable"), Configured->Elements->GetElement(), EAscendElement::Earth);
	Source->Die();
	TestFalse(TEXT("Dead actor cannot select an element"), Elements->SetElement(EAscendElement::Wind));
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
