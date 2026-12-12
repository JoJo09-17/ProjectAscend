#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/Dragon/AscendDragonHazard.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Animation/AnimMontage.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDragonElementsTest,"Ascend.Combat.Enemy.ElementalDragonElements",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendDragonElementsTest::RunTest(const FString&)
{
	UClass* Class=LoadClass<AAscendElementalDragon>(nullptr,TEXT("/Game/Blueprints/AI/BP_ElementalDragon.BP_ElementalDragon_C"));
	if (!TestNotNull(TEXT("Fire dragon blueprint"),Class)) { return false; }
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("DragonElements")),GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Floor=World->SpawnActor<AActor>();
	auto* Box=NewObject<UBoxComponent>(Floor); Floor->SetRootComponent(Box); Box->SetBoxExtent(FVector(5000,5000,30)); Box->SetCollisionProfileName(TEXT("BlockAll")); Box->RegisterComponent(); Floor->SetActorLocation(FVector(0,0,-30));
	auto* Dragon=World->SpawnActor<AAscendElementalDragon>(Class,FVector(0,0,112),FRotator::ZeroRotator,Spawn); Dragon->DispatchBeginPlay(); Dragon->SetActorTickEnabled(false);
	Dragon->DragonProfile=DuplicateObject(Dragon->DragonProfile,Dragon); Dragon->MeleeCombat->Profile=Dragon->DragonProfile;
	const float FireMultiplier=Dragon->Elements->GetAttackMultiplier();
	auto MakePlayer=[&](FVector Location)
	{
		auto* Hero=World->SpawnActor<AAscendCharacterBase>(Location,FRotator::ZeroRotator,Spawn);
		auto* PC=World->SpawnActor<APlayerController>(); PC->PlayerState=World->SpawnActor<AAscendPlayerState>(); PC->Possess(Hero); Hero->DispatchBeginPlay();
		auto* ASC=Hero->GetAbilitySystemComponent();
		if (!ASC->GetSet<UAscendAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000); ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
		return Hero;
	};
	auto* Near=MakePlayer(FVector(300,0,100)); auto* Far=MakePlayer(FVector(2500,0,100));
	Dragon->ReleaseRoar();
	TestTrue(TEXT("All players stagger, including outside push radius"),Near->IsStaggered() && Far->IsStaggered());
	TestTrue(TEXT("Near player launches outward"),Near->GetCharacterMovement()->PendingLaunchVelocity.X>0);
	TestTrue(TEXT("Far player is not knocked back"),Far->GetCharacterMovement()->PendingLaunchVelocity.IsNearlyZero());
	TestFalse(TEXT("Stagger owns no attack movement lock"),Near->MeleeCombat->IsAttackMovementLocked());
	TestFalse(TEXT("Dodge cannot interrupt stagger"),Near->TryInterruptNormalAttack());
	TestFalse(TEXT("Ranged cannot fire through stagger"),Near->PlayRangedAttackAnimation());
	Near->CrowdControl->ClearStagger(); Far->CrowdControl->ClearStagger();
	TestFalse(TEXT("Stagger explicitly releases"),Near->IsStaggered());
	Near->CrowdControl->ApplyStagger(.01f,FVector::ZeroVector); World->Tick(LEVELTICK_All,.03f);
	TestFalse(TEXT("Expired stagger releases without montage callback"),Near->IsStaggered());
	Near->SetActorLocation(FVector(300,0,100)); Near->GetCharacterMovement()->StopMovementImmediately();
	auto* Meteor=NewObject<UAscendDragonSkillProfile>(Dragon); Meteor->MaxActiveMeteors=99;
	Dragon->TakeOffOrigin=Dragon->GetActorLocation();
	for (int32 I=0;I<12;++I) { Dragon->SpawnSkillHazard(Meteor,FVector(300,I*160,100),FVector::ForwardVector); }
	TestEqual(TEXT("Global cap includes warning and flight, clamps invalid DA above eight"),AAscendDragonHazard::CountMeteors(World),8);
	auto* Other=World->SpawnActor<AAscendElementalDragon>(Class,FVector(-600,0,112),FRotator::ZeroRotator,Spawn); Other->DispatchBeginPlay(); Other->SetActorTickEnabled(false);
	TestFalse(TEXT("Second fire dragon shares cap"),Other->SpawnSkillHazard(Meteor,FVector(900,0,100),FVector::ForwardVector));
	Dragon->CancelTakeOffSkill();
	TestEqual(TEXT("Cancel removes pending impacts and frees global capacity"),AAscendDragonHazard::CountMeteors(World),0);
	Meteor->Damage=28; Meteor->WarningSeconds=.5f; Meteor->SpawnHeight=400; Meteor->Speed=1000; Meteor->StaggerSeconds=0;
	TestTrue(TEXT("Meteor finds floor"),Dragon->SpawnSkillHazard(Meteor,FVector(300,0,100),FVector::ForwardVector));
	auto HP=[&]() { return Near->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()); };
	const float Before=HP();
	AAscendDragonHazard* Hazard=nullptr; for (TActorIterator<AAscendDragonHazard> It(World);It;++It) { if (!It->IsActorBeingDestroyed()) { Hazard=*It; break; } }
	if (TestNotNull(TEXT("Meteor spawned"),Hazard))
	{
		Hazard->Tick(.2f); TestEqual(TEXT("Warning never damages"),HP(),Before);
		Hazard->Tick(.31f); Hazard->Tick(.5f);
		TestEqual(TEXT("Falling meteor deals configured GAS damage once"),HP(),Before-28.f*FireMultiplier);
		Hazard->Tick(.5f); TestEqual(TEXT("Repeated impact tick cannot duplicate damage"),HP(),Before-28.f*FireMultiplier);
	}
	Dragon->CancelTakeOffSkill();
	TestFalse(TEXT("No floor rejects spawn"),Dragon->SpawnSkillHazard(Meteor,FVector(9000,0,100),FVector::ForwardVector));
	for (const TCHAR* Element : {TEXT("Wind"),TEXT("Thunder"),TEXT("Water"),TEXT("Fire"),TEXT("Earth")})
	{
		const FString Path=FString::Printf(TEXT("/Game/Combat/ElementalDragon/Elements/DA_Dragon_%s.DA_Dragon_%s"),Element,Element);
		auto* Profile=LoadObject<UAscendDragonProfile>(nullptr,*Path);
		if (TestNotNull(*Path,Profile)) { TestNotNull(TEXT("Element skill DA"),Profile->TakeOffSkill.Get()); TestNotNull(TEXT("Shared hit material"),Profile->HitReactionMaterial.Get()); }
	}
	for (auto Pattern : {EAscendDragonSkillPattern::WindFan,EAscendDragonSkillPattern::ThunderField,EAscendDragonSkillPattern::TidalWave,EAscendDragonSkillPattern::EarthLine})
	{
		auto* Skill=NewObject<UAscendDragonSkillProfile>(Dragon); Skill->Pattern=Pattern; Skill->WarningSeconds=.1f;
		Skill->Damage=10; Skill->StaggerSeconds=.25f; Skill->Knockback=0; Skill->Knockup=0;
		Skill->Speed=1000; Skill->WaveRadius=1000;
		Near->CrowdControl->ClearStagger(); Near->SetActorLocation(FVector(300,0,100));
		const FVector Center=Pattern==EAscendDragonSkillPattern::WindFan ? FVector(0,0,100) : (Pattern==EAscendDragonSkillPattern::TidalWave ? FVector(0,0,100) : FVector(300,0,100));
		TestTrue(TEXT("Each non-fire skill can spawn"),Dragon->SpawnSkillHazard(Skill,Center,FVector::ForwardVector));
		AAscendDragonHazard* Active=nullptr; for (TActorIterator<AAscendDragonHazard> It(World);It;++It) { if (!It->IsActorBeingDestroyed()) { Active=*It; break; } }
		if (Active)
		{
			const float Health=HP(); Active->Tick(.09f); TestEqual(TEXT("All patterns respect warning window"),HP(),Health);
			Active->Tick(.5f);
			TestEqual(TEXT("Each pattern resolves elemental GAS damage"),HP(),Health-10.f*FireMultiplier);
			TestTrue(TEXT("Skill impact staggers living player"),Near->IsStaggered());
			Active->Tick(.05f); TestEqual(TEXT("Wave/field/projectile hits each victim only once"),HP(),Health-10.f*FireMultiplier);
		}
		Dragon->CancelTakeOffSkill();
	}
	Dragon->DragonProfile->TakeOffSkill=Meteor;
	Dragon->MulticastPlayAction(Dragon->Settings().TakeOffMontage,1.f,INDEX_NONE,EAscendDragonState::TakingOff);
	auto* Montage=Dragon->ActionMontage.Get(); const int32 ID=Dragon->ActionInstance;
	Dragon->HandleCombatNotify(Montage,ID+1,EAscendDragonEvent::TakeOffSkill);
	TestEqual(TEXT("Stale takeoff notification rejected"),AAscendDragonHazard::CountMeteors(World),0);
	Dragon->HandleCombatNotify(Montage,ID,EAscendDragonEvent::TakeOffSkill);
	const int32 Count=AAscendDragonHazard::CountMeteors(World);
	TestTrue(TEXT("Takeoff notify releases a skill"),Count>0);
	Dragon->HandleCombatNotify(Montage,ID,EAscendDragonEvent::TakeOffSkill);
	TestEqual(TEXT("Duplicate takeoff notification does not release twice"),AAscendDragonHazard::CountMeteors(World),Count);
	Dragon->Die(); TestEqual(TEXT("Caster death cleans all meteors"),AAscendDragonHazard::CountMeteors(World),0);
	Near->CrowdControl->ApplyStagger(1.f,FVector::ZeroVector); Near->Die(); TestFalse(TEXT("Victim death clears stagger"),Near->IsStaggered());
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return true;
}
#endif
