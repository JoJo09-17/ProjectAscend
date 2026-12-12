#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementCrystal.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "AscendGameplayTags.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementCrystalTest,"Ascend.Combat.Elements.CrystalInteraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendElementCrystalTest::RunTest(const FString&)
{
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("CrystalWorld")),GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Player=World->SpawnActor<AAscendPlayerCharacter>(FVector(0,0,96),FRotator::ZeroRotator,Spawn);
	Player->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
	auto* PC=World->SpawnActor<AAscendPlayerController>();
	PC->Possess(Player);
	auto* ASC=Player->GetAbilitySystemComponent();
	ASC->InitAbilityActorInfo(Player,Player);
	if (!ASC->GetSet<UAscendAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Player)); }
	Player->DispatchBeginPlay();
	Player->Elements->InitializeAbilitySystem(ASC);
	auto* Fire=World->SpawnActor<AAscendElementCrystal>(FVector(150,0,0),FRotator::ZeroRotator,Spawn);
	Fire->Element=EAscendElement::Fire;
	auto* Water=World->SpawnActor<AAscendElementCrystal>(FVector(900,0,0),FRotator::ZeroRotator,Spawn);
	Water->Element=EAscendElement::Water;
	TestEqual(TEXT("Only nearby station is targeted"),AAscendElementCrystal::FindNearest(Player),Fire);
	TestFalse(TEXT("Remote station rejects interaction"),Water->TryInteract(Player));
	PC->Input_AbilityInputTagPressed(AscendGameplayTags::InputTag_Ability_Jump);
	TestEqual(TEXT("Actual A/Jump route selects fire"),Player->Elements->GetElement(),EAscendElement::Fire);
	TestEqual(TEXT("First interaction awards ten"),Player->Elements->GetAffinity(EAscendElement::Fire),10.f);
	PC->Input_AbilityInputTagPressed(AscendGameplayTags::InputTag_Ability_Jump);
	TestEqual(TEXT("Held or duplicated press does not stack"),Player->Elements->GetAffinity(EAscendElement::Fire),10.f);
	PC->Input_AbilityInputTagReleased(AscendGameplayTags::InputTag_Ability_Jump);
	Player->SetActorLocation(FVector(800,0,96));
	PC->Input_AbilityInputTagPressed(AscendGameplayTags::InputTag_Ability_Jump);
	PC->Input_AbilityInputTagReleased(AscendGameplayTags::InputTag_Ability_Jump);
	TestEqual(TEXT("A can switch to water"),Player->Elements->GetElement(),EAscendElement::Water);
	TestTrue(TEXT("Water increases resource cap ten percent"),FMath::IsNearlyEqual(ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute()),110.f, .001f));
	TestEqual(TEXT("Inactive fire no longer boosts damage"),Player->Elements->GetAttackMultiplier(),1.f);
	Player->SetActorLocation(FVector(0,0,96));
	Player->CrowdControl->ApplyStagger(1.f,FVector::ZeroVector);
	TestTrue(TEXT("Nearby A is consumed even when stagger rejects selection"),PC->TryInteractWithElementCrystal());
	TestEqual(TEXT("Stagger preserves selected element"),Player->Elements->GetElement(),EAscendElement::Water);
	Player->CrowdControl->ClearStagger();
	Player->SetActorLocation(FVector(-1000,0,96));
	TestFalse(TEXT("Outside range A remains available to normal jump"),PC->TryInteractWithElementCrystal());
	Player->Die();
	TestFalse(TEXT("Dead character cannot interact"),Fire->TryInteract(Player));
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
