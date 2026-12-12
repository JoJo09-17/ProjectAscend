#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/AscendCombatHUDData.h"
#include "AscendGameplayTags.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystem/Definition/AscendAbilityDefinition.h"
#include "AbilitySystem/Fragments/AscendAbilityFragment_InputBinding.h"
#include "AbilitySystem/Fragments/AscendAbilityFragment_UIData.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "NativeGameplayTags.h"
#include "Player/AscendPlayerController.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_HUDTestCooldown, "Gameplay.Cooldown.HUDTest");

namespace
{
	struct FHUDSkillTestWorld
	{
		UWorld* World;
		AAscendCharacterBase* Hero;
		AAscendPlayerState* PlayerState;
		AAscendPlayerController* Controller;
		FHUDSkillTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("HUDSkillWorld")));
			auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Hero = World->SpawnActor<AAscendCharacterBase>(FVector(0,0,100), FRotator::ZeroRotator, Spawn);
			PlayerState = World->SpawnActor<AAscendPlayerState>();
			Hero->SetPlayerState(PlayerState);
			Controller = World->SpawnActor<AAscendPlayerController>();
			// Runtime PlayerState actors are owned by their player controller. GAS walks
			// that owner chain (not the avatar) when it resolves the player's slot facade.
			PlayerState->SetOwner(Controller);
		}
		~FHUDSkillTestWorld()
		{
			Hero->Destroy(); Controller->Destroy(); PlayerState->Destroy();
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
		void Start()
		{
			Hero->DispatchBeginPlay(); Controller->Possess(Hero);
			Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendHUDSkillRoutingTest, "Ascend.UI.HUD.SkillRoutingAndReadOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendHUDSkillRoutingTest::RunTest(const FString&)
{
	FHUDSkillTestWorld Fixture;
	auto* Hero = Fixture.Hero;
	auto* Combat = Hero->MeleeCombat.Get();
	Combat->Profile = NewObject<UAscendMeleeProfile>(Hero);
	Combat->Profile->CombatStyle = EAscendCombatProfileStyle::Saber;
	auto* MeleeSkill = NewObject<UAscendFighterSkillProfile>(Hero);
	MeleeSkill->InputTag = AscendGameplayTags::InputTag_Ability_Slot3;
	MeleeSkill->ActivationEnergyCost = 20.f;
	MeleeSkill->CooldownSeconds = 5.f;
	Combat->Profile->SaberSkill1 = MeleeSkill;
	Fixture.Start();
	auto* ASC = Cast<UAscendAbilitySystemComponent>(Hero->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("Fixture has the player ASC"), ASC)) { return false; }
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(), 100.f);
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 19.f);
	auto* Definition = NewObject<UAscendAbilityDefinition>(Hero);
	Definition->Ability = UAscendMeleeAbility::StaticClass();
	Definition->Fragments.AddDefaulted_GetRef().InitializeAs<FAscendAbilityFragment_InputBinding>();
	Definition->Fragments.Last().GetMutable<FAscendAbilityFragment_InputBinding>().bSupportsSlotBinding = true;
	Definition->Fragments.AddDefaulted_GetRef().InitializeAs<FAscendAbilityFragment_UIData>();
	Definition->Fragments.Last().GetMutable<FAscendAbilityFragment_UIData>().AbilityName = FText::FromString(TEXT("GAS fallback"));
	FGameplayAbilitySpec Granted(Definition->Ability, 1);
	const auto Handle = ASC->GiveAscendAbility(Granted, Definition);
	if (!TestTrue(TEXT("Fixture controller exposes input slot 3"), ASC->IsSupportedSlotInputTag(AscendGameplayTags::InputTag_Ability_Slot3)) ||
		!TestTrue(TEXT("Fixture GAS ability was granted"), Handle.IsValid()) ||
		!TestTrue(TEXT("GAS ability occupies the same input slot"), ASC->AssignAbilityToSlot(Handle, AscendGameplayTags::InputTag_Ability_Slot3)))
	{ return false; }
	const int32 AbilitiesBefore = ASC->GetActivatableAbilities().Num();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const auto State = UAscendCombatHUDData::QuerySkill(Hero, 3);
		TestTrue(TEXT("Controller's melee route takes precedence even while unusable"), State.SourceAsset == MeleeSkill);
		TestTrue(TEXT("Actual activation energy requirement blocks this slot"), State.bOccupied && State.bResourceBlocked && !State.bAvailable);
		TestEqual(TEXT("Cost comes from the skill DA"), State.EnergyCost, 20.f);
		TestEqual(TEXT("Polling never invents a cooldown"), State.CooldownRemaining, 0.f);
	}
	TestEqual(TEXT("HUD reads never grant a melee ability"), ASC->GetActivatableAbilities().Num(), AbilitiesBefore);
	TestEqual(TEXT("HUD reads never spend energy"), ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 19.f);
	TestFalse(TEXT("HUD reads never start an attack"), Combat->IsAttacking());
	MeleeSkill->InputTag = AscendGameplayTags::InputTag_Ability_Slot2;
	const auto Fallback = UAscendCombatHUDData::QuerySkill(Hero, 3);
	TestTrue(TEXT("Changing the real melee binding immediately exposes GAS in the old slot"), Fallback.SourceAsset == Definition);
	TestEqual(TEXT("GAS UIData supplies the display name"), Fallback.DisplayName.ToString(), FString(TEXT("GAS fallback")));
	TestTrue(TEXT("Rebound melee skill follows its new input slot"), UAscendCombatHUDData::QuerySkill(Hero, 2).SourceAsset == MeleeSkill);
	TestFalse(TEXT("Missing slots stay empty"), UAscendCombatHUDData::QuerySkill(Hero, 1).bOccupied);
	TestFalse(TEXT("Invalid slot cannot show a phantom ability"), UAscendCombatHUDData::QuerySkill(Hero, 4).bOccupied);
	TestFalse(TEXT("Missing pawn is safe"), UAscendCombatHUDData::QuerySkill(nullptr, 1).bOccupied);
	TestEqual(TEXT("Unknown physical mapping has only a neutral slot label"), Fallback.KeyboardLabel, FString(TEXT("3")));
	TestTrue(TEXT("Unknown gamepad mapping does not invent a button"), Fallback.GamepadLabel.IsEmpty());

	Definition->CooldownTags.AddTag(TAG_HUDTestCooldown);
	Definition->CooldownDuration = FScalableFloat(99.f);
	auto* Effect = NewObject<UGameplayEffect>(Hero);
	Effect->DurationPolicy = EGameplayEffectDurationType::HasDuration;
	Effect->DurationMagnitude = FScalableFloat(4.125f);
	FGameplayEffectSpec EffectSpec(Effect, ASC->MakeEffectContext(), 1.f);
	EffectSpec.DynamicGrantedTags.AddTag(TAG_HUDTestCooldown);
	const auto EffectHandle = ASC->ApplyGameplayEffectSpecToSelf(EffectSpec);
	if (!TestTrue(TEXT("Fixture installs the actual duration effect"), EffectHandle.IsValid())) { return false; }
	const auto Cooling = UAscendCombatHUDData::QuerySkill(Hero, 3);
	TestTrue(TEXT("GAS cooldown uses the live effect's fractional remaining time"), FMath::IsNearlyEqual(Cooling.CooldownRemaining, 4.125f, .001f));
	TestTrue(TEXT("GAS total duration comes from that same effect, not the DA base duration"), FMath::IsNearlyEqual(Cooling.CooldownDuration, 4.125f, .001f));
	ASC->RemoveActiveGameplayEffect(EffectHandle);
	TestEqual(TEXT("Removing an effect clears the displayed cooldown immediately"), UAscendCombatHUDData::QuerySkill(Hero, 3).CooldownRemaining, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendHUDSkillCooldownTest, "Ascend.UI.HUD.RealMeleeCooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendHUDSkillCooldownTest::RunTest(const FString&)
{
	auto* Saved = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
	auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!Saved || !Saved->SaberSkill1 || Saved->SaberSkill1->Stages.IsEmpty() || !Saved->SaberSkill1->Stages[0].Montage || !Mesh)
	{ AddError(TEXT("Saved Saber primary montage fixture is missing")); return false; }
	FHUDSkillTestWorld Fixture;
	auto* Hero = Fixture.Hero;
	auto* Combat = Hero->MeleeCombat.Get();
	Combat->Profile = DuplicateObject<UAscendMeleeProfile>(Saved, Hero);
	// A transient single-stage skill uses an existing primary montage. This test is
	// independent of whether secondary/ultimate content has been authored yet.
	Combat->Profile->SaberUltimate = NewObject<UAscendFighterSkillProfile>(Hero);
	auto* Skill = Combat->Profile->SaberUltimate.Get();
	Skill->Execution = EAscendMeleeSkillExecution::SingleAttack;
	Skill->Stages.Add(Saved->SaberSkill1->Stages[0]);
	Skill->Stages[0].bBlinkBehindLockedTarget = false;
	Skill->CooldownSeconds = 5.125f; // Transient fixture, never the content DA.
	Skill->ActivationEnergyCost = 20.f;
	Skill->InputTag = AscendGameplayTags::InputTag_Ability_Slot1;
	Hero->GetMesh()->SetSkeletalMesh(Mesh);
	auto* Floor = Fixture.World->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(Box); Box->SetBoxExtent(FVector(10000,10000,20));
	Box->SetCollisionProfileName(TEXT("BlockAll")); Box->RegisterComponent(); Floor->SetActorLocation(FVector(0,0,-20));
	Fixture.Start();
	auto* ASC = Hero->GetAbilitySystemComponent();
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(), 100.f);
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), 100.f);
	if (!TestTrue(TEXT("The actual ultimate activates through the combat component"), Combat->RequestMeleeSkill(3))) { return false; }
	const auto Started = UAscendCombatHUDData::QuerySkill(Hero, 1);
	TestTrue(TEXT("Input slot 1 shows skill ordinal 3, not skill ordinal 1"), Started.SourceAsset == Skill && Started.bActive);
	TestTrue(TEXT("HUD starts only the real committed cooldown"), FMath::IsNearlyEqual(Started.CooldownRemaining, 5.125f, .001f));
	TestTrue(TEXT("Total cooldown retains fractional precision"), FMath::IsNearlyEqual(Started.CooldownDuration, 5.125f, .001f));
	TestEqual(TEXT("HUD does not duplicate the activation cost"), ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), 80.f);
	Combat->CancelAttack();
	const auto Cancelled = UAscendCombatHUDData::QuerySkill(Hero, 1);
	TestFalse(TEXT("Cancel immediately clears active presentation"), Cancelled.bActive);
	TestTrue(TEXT("Cancel preserves cooldown and blocks readiness"), Cancelled.CooldownRemaining > 5.f && !Cancelled.bAvailable);
	Fixture.World->Tick(LEVELTICK_All, .25f);
	const auto Later = UAscendCombatHUDData::QuerySkill(Hero, 1);
	TestTrue(TEXT("Countdown advances from world time without a HUD timer"), FMath::IsNearlyEqual(Later.CooldownRemaining, 4.875f, .01f));
	TestTrue(TEXT("Polling preserves combat cooldown precision"), FMath::IsNearlyEqual(Later.CooldownRemaining, Combat->GetMeleeSkillCooldownRemaining(3), .001f));
	Floor->Destroy();
	return true;
}
#endif
