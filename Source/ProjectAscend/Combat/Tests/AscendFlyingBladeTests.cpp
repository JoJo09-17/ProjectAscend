#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFlyingBladeProfile.h"
#include "Combat/AscendCameraShake.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFlyingBladeTest,"Ascend.Combat.Saber.FlyingBlade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendFlyingBladeTest::RunTest(const FString&)
{
	auto* Profile=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
	auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!Profile || !Mesh || Profile->LightFourthHeavyFollowUps.Num()!=4) { AddError(TEXT("Missing branch assets")); return false; }
	for (int32 I=0; I<3; ++I)
	{
		const auto* Flight=Profile->LightFourthHeavyFollowUps[I].FlyingBlade.Get();
		if (!Flight || !Flight->IsValidFlight()) { AddError(TEXT("Missing valid baked flight")); return false; }
		TestTrue(TEXT("Release and catch meet the held grip exactly"),Flight->Sample(Flight->ReleaseTime).Equals(FTransform::Identity) && Flight->Sample(Flight->CatchTime).Equals(FTransform::Identity));
		TestTrue(TEXT("Authored throw really separates from the hand"),Flight->Sample((Flight->ReleaseTime+Flight->CatchTime)*.5f).GetLocation().Size()>200.f);
	}
	TestNull(TEXT("Fourth stage remains a held-blade finisher"),Profile->LightFourthHeavyFollowUps[3].FlyingBlade.Get());
	const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("FlyingBladeWorld"),EUniqueObjectNameOptions::GloballyUnique);
	auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	auto* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	TArray<AActor*> Fixtures;
	auto Spawn=[&](bool Enemy,FVector Location)
	{
		AAscendCharacterBase* Actor=Enemy ? World->SpawnActor<AAscendEnemyCharacter>(Location,FRotator::ZeroRotator) : World->SpawnActor<AAscendCharacterBase>(Location,FRotator::ZeroRotator);
		Fixtures.Add(Actor);
		AAscendPlayerState* State=Enemy ? nullptr : World->SpawnActor<AAscendPlayerState>();
		if (State) { Actor->SetPlayerState(State); Fixtures.Add(State); }
		Actor->GetMesh()->SetSkeletalMesh(Mesh); Actor->GetMesh()->SetAnimInstanceClass(Profile->LocomotionAnimClass);
		Actor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		auto* ASC=Actor->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(State ? static_cast<AActor*>(State) : Actor,Actor);
		if (!ASC->GetSet<UAscendAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Actor)); }
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),10000.f);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),10000.f);
		ASC->SetNumericAttributeBase(UAscendAttributeSet::GetDamageAttribute(),0.f);
		Actor->MeleeCombat->Character=Actor;
		Actor->MeleeCombat->Profile=DuplicateObject<UAscendMeleeProfile>(Profile,Actor);
		Actor->MeleeCombat->Profile->HitReactionMaterial=nullptr;
		return Actor;
	};
	for (bool EnemySource : {false,true})
	{
		auto* Source=Spawn(EnemySource,FVector(-500,0,100));
		auto* Target=Spawn(!EnemySource,FVector(0,0,100));
		auto* Other=Spawn(!EnemySource,FVector(0,150,100));
		auto* Combat=Source->MeleeCombat.Get();
		Combat->CreateWeapon();
		auto* Anim=Source->GetMesh()->GetAnimInstance();
		auto EnterFlight=[&]()
		{
			Combat->CancelAttack(); Anim->Montage_Stop(0.f);
			Source->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Combat->ComboIndex=3; Combat->LastAttackEnd=World->GetTimeSeconds();
			TestTrue(TEXT("Fourth light starts"),Combat->RequestAttack(false));
			Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Combat->GetComboTransitionTime()+.01f);
			TestTrue(TEXT("Heavy enters throwing branch"),Combat->RequestAttack(true));
		};
		EnterFlight();
		const auto* Flight=Combat->CurrentAttack.FlyingBlade.Get();
		if (!Flight) { AddError(TEXT("Branch did not select flying profile")); continue; }
		const auto Grip=Combat->WeaponVisual->GetRelativeTransform();
		TestTrue(TEXT("Combo cannot cut the blade's return short"),Combat->GetComboTransitionTime()>=Flight->CatchTime);
		TArray<FHitResult> Hits;
		for (int I=0;I<8;++I) { Hits.Add(FHitResult(Target,Target->GetCapsuleComponent(),Target->GetActorLocation(),FVector::UpVector)); }
		auto* TargetASC=Target->GetAbilitySystemComponent();
		const float Before=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
		TestTrue(TEXT("Confirmed flight hit reports contact"),Combat->ApplyFlyingBladeHits(Hits,Source->GetActorLocation(),.5f));
		const float After=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
		TestTrue(TEXT("Duplicate sweep hits damage once per interval"),FMath::IsNearlyEqual(Before-After,Combat->CurrentAttack.Damage*Flight->TickDamageScale));
		const FVector BeforePush=Target->GetActorLocation();
		Combat->UpdateFlyingBladePush(.05f);
		const FVector PushDelta=Target->GetActorLocation()-BeforePush;
		TestTrue(TEXT("Confirmed flight damage smoothly pushes away without lifting"),PushDelta.X>1.f && FMath::Abs(PushDelta.Y)<.01f && FMath::Abs(PushDelta.Z)<.01f);
		TestTrue(TEXT("Duplicate contacts do not stack knockback speed"),PushDelta.Size()<=Flight->KnockbackSpeed*.05f+.01f);
		const float PushRemaining=Combat->FlyingBladePushes.FindChecked(Target).Remaining;
		Combat->ApplyFlyingBladeHits(Hits,Source->GetActorLocation(),.55f);
		TestEqual(TEXT("Non-damaging contact cannot refresh knockback"),Combat->FlyingBladePushes.FindChecked(Target).Remaining,PushRemaining);
		TestEqual(TEXT("No frame-rate-dependent extra damage between ticks"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),After);
		Combat->ApplyFlyingBladeHits(Hits,Source->GetActorLocation(),.61f);
		TestEqual(TEXT("Next damage refreshes rather than stacks push"),Combat->FlyingBladePushes.FindChecked(Target).Remaining,Flight->KnockbackDuration);
		TestTrue(TEXT("Continued contact damages the same enemy again"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<After);
		Hits.Add(FHitResult(Other,Other->GetCapsuleComponent(),Other->GetActorLocation(),FVector::UpVector));
		Combat->ApplyFlyingBladeHits(Hits,Source->GetActorLocation(),.62f);
		TestTrue(TEXT("Other enemies own independent damage intervals"),Other->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<10000.f);
		auto* Wall=World->SpawnActor<AActor>(); Fixtures.Add(Wall);
		auto* Box=NewObject<UBoxComponent>(Wall); Wall->SetRootComponent(Box);
		Box->SetBoxExtent(FVector(15,200,200)); Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Box->SetCollisionResponseToAllChannels(ECR_Block); Box->RegisterComponent();
		Wall->SetActorLocation(FVector(-250,0,100));
		const float CoveredHealth=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
		TestFalse(TEXT("Cover rejects repeated damage and contact feedback"),Combat->ApplyFlyingBladeHits(Hits,Source->GetActorLocation(),.8f));
		TestEqual(TEXT("Flying blade cannot damage through a wall"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),CoveredHealth);
		Wall->Destroy();
		// A wall behind the victim blocks the outward displacement, independently
		// of the attacker's line of sight. The capsule must never tunnel through it.
		auto* PushWall=World->SpawnActor<AActor>(); Fixtures.Add(PushWall);
		auto* PushBox=NewObject<UBoxComponent>(PushWall); PushWall->SetRootComponent(PushBox);
		PushBox->SetBoxExtent(FVector(10,200,200)); PushBox->SetCollisionObjectType(ECC_WorldStatic);
		PushBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); PushBox->SetCollisionResponseToAllChannels(ECR_Block); PushBox->RegisterComponent();
		const float BeforeWallPush=Target->GetActorLocation().X;
		PushWall->SetActorLocation(Target->GetActorLocation()+FVector(Target->GetCapsuleComponent()->GetScaledCapsuleRadius()+12.f,0,0));
		Combat->UpdateFlyingBladePush(.15f);
		TestTrue(TEXT("Knockback respects the capsule's blocking collision"),Target->GetActorLocation().X<=BeforeWallPush+2.1f);
		TestTrue(TEXT("Blocked push is removed"),!Combat->FlyingBladePushes.Contains(Target));
		PushWall->Destroy();
		Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,.65f); Combat->UpdateFlyingBlade();
		TestTrue(TEXT("Actual weapon visual moves off its grip during flight"),Combat->IsBladeInFlight() && !Combat->WeaponVisual->GetRelativeTransform().Equals(Grip,1.f));
		Combat->RequestAttack(true);
		TestTrue(TEXT("Buffered heavy cannot skip catching the blade"),Combat->CurrentAttack.FlyingBlade==Flight);
		if (!EnemySource)
		{
			auto* PC=World->SpawnActor<AAscendPlayerController>(); Fixtures.Add(PC); PC->Possess(Source); PC->SpawnPlayerCameraManager();
			auto* Feedback=Source->CombatFeedback.Get();
			Feedback->SetSustainedContact(true,Flight->ContactFeedback);
			const int64 Handle=Feedback->GetSustainedRumbleHandle();
			Feedback->SetSustainedContact(true,Flight->ContactFeedback);
			TestTrue(TEXT("Contact retains one continuous rumble handle"),Handle!=0 && Handle==Feedback->GetSustainedRumbleHandle());
			Feedback->PlayHitLanded(FVector::ForwardVector);
			TestTrue(TEXT("Normal impacts cannot steal sustained contact feedback"),Feedback->IsSustainedContactActive());
			Feedback->SetSustainedContact(false,Flight->ContactFeedback);
			TestFalse(TEXT("Leaving contact stops both sustained channels"),Feedback->IsSustainedContactActive() || Feedback->GetSustainedRumbleHandle()!=0);
			Feedback->SetSustainedContact(true,Flight->ContactFeedback);
		}
		TestTrue(TEXT("Dodge interrupts flight even with queued heavy input"),Source->TryInterruptNormalAttack());
		TestTrue(TEXT("Dodge restores grip and clears flight, damage cadence, feedback and movement lock"),
			!Combat->IsBladeInFlight() && Combat->WeaponVisual->GetRelativeTransform().Equals(Grip) && Combat->FlyingBladeNextDamageAt.IsEmpty() &&
			!Combat->bQueuedFollowUp && !Combat->IsDamageWindowOpen() && !Combat->IsAttackMovementLocked() && !Source->CombatFeedback->IsSustainedContactActive());
		TestTrue(TEXT("Dodge cancels outstanding knockback"),Combat->FlyingBladePushes.IsEmpty());
		EnterFlight(); Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,.6f); Combat->UpdateFlyingBlade();
		Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Flight->CatchTime+.01f); Combat->UpdateFlyingBlade();
		TestTrue(TEXT("Natural catch restores the only visible blade"),!Combat->IsBladeInFlight() && Combat->WeaponVisual->GetRelativeTransform().Equals(Grip));
		Combat->UpdateFlyingBlade(); TestFalse(TEXT("Recovery never launches the blade again"),Combat->IsBladeInFlight());
		EnterFlight(); Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,.6f); Combat->UpdateFlyingBlade();
		Anim->Montage_Play(Profile->LightAttacks[0].Montage);
		TestTrue(TEXT("External skill replacement restores grip and clears flight"),!Combat->IsBladeInFlight() && Combat->WeaponVisual->GetRelativeTransform().Equals(Grip));
		EnterFlight(); Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,.6f); Combat->UpdateFlyingBlade();
		if (auto* Enemy=Cast<AAscendEnemyCharacter>(Source))
		{
			Enemy->HandleDamageReaction(nullptr,nullptr);
			TestFalse(TEXT("Enemy hit reaction cancels the flying blade"),Combat->IsBladeInFlight());
		}
		Source->Die();
		TestFalse(TEXT("Death clears blade, damage window, feedback and queued attack"),Combat->IsBladeInFlight() || Combat->IsDamageWindowOpen() || Source->CombatFeedback->IsSustainedContactActive() || Combat->bQueuedFollowUp);
		Source->Destroy(); Target->Destroy(); Other->Destroy();
	}
	for (auto* Actor:Fixtures) { if (IsValid(Actor)) { Actor->Destroy(); } }
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
