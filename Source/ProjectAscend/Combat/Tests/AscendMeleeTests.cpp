#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimMontage.h"
#include "Combat/AscendMeleeAbility.h"
#include "Player/AscendPlayerController.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendProjectileProfile.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "EngineUtils.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendRangedNotify.h"
#include "Character/Player/AscendCharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMeleeSweepTest, "Ascend.Combat.Melee.ContinuousSweep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMeleeSweepTest::RunTest(const FString& Parameters)
{
	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MeleeSweepWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	WorldContext.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AAscendCharacterBase* Source = World->SpawnActor<AAscendCharacterBase>(FVector(-500,0,0), FRotator::ZeroRotator);
	AAscendEnemyCharacter* Target = World->SpawnActor<AAscendEnemyCharacter>(FVector(0,0,0), FRotator::ZeroRotator);
	Target->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Target->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
	Target->GetCapsuleComponent()->SetCapsuleSize(8,20);
	TArray<FHitResult> Hits;
	const FVector Extent(45,3,3);
	UAscendMeleeCombatComponent::SweepBlade(World, FTransform(FQuat::Identity,FVector(0,-100,0)), FTransform(FQuat::Identity,FVector(0,100,0)), Extent, Source, Hits);
	TestTrue(TEXT("A fast translated blade cannot tunnel through a narrow target"), Hits.ContainsByPredicate([Target](const FHitResult& H) { return H.GetActor()==Target; }));
	Target->SetActorLocation(FVector(60,60,0));
	Hits.Reset();
	UAscendMeleeCombatComponent::SweepBlade(World, FTransform(FQuat::Identity,FVector::ZeroVector), FTransform(FRotator(0,90,0),FVector::ZeroVector), FVector(100,3,3), Source, Hits);
	TestTrue(TEXT("Rotation is swept, not just blade center translation"), Hits.ContainsByPredicate([Target](const FHitResult& H) { return H.GetActor()==Target; }));
	Hits.Reset();
	UAscendMeleeCombatComponent::SweepBlade(World, FTransform(FQuat::Identity,FVector(0,500,0)), FTransform(FQuat::Identity,FVector(100,500,0)), Extent, Source, Hits);
	TestTrue(TEXT("An out-of-range target is not hit"), Hits.IsEmpty());
	TestTrue(TEXT("Player and enemy are hostile"), UAscendMeleeCombatComponent::AreHostile(Source,Target));
	TestFalse(TEXT("Self hits are rejected"), UAscendMeleeCombatComponent::AreHostile(Target,Target));
	AAscendEnemyCharacter* Ally = World->SpawnActor<AAscendEnemyCharacter>(FVector(500,0,0), FRotator::ZeroRotator);
	TestFalse(TEXT("Enemies do not damage their allies"), UAscendMeleeCombatComponent::AreHostile(Ally,Target));
	for (AAscendCharacterBase* Actor : {Source, static_cast<AAscendCharacterBase*>(Target)})
	{
		UAscendMeleeCombatComponent* Combat = Actor->FindComponentByClass<UAscendMeleeCombatComponent>();
		Combat->Character = Actor;
		UCharacterMovementComponent* Movement = Actor->GetCharacterMovement();
		Movement->SetMovementMode(MOVE_Walking);
		Movement->Velocity = FVector(300,0,0);
		Actor->AddMovementInput(FVector::ForwardVector, 1.f, true);
		Combat->LockAttackMovement();
		Combat->LockAttackMovement();
		TestTrue(TEXT("Shared melee lock disables movement for player and enemy"), Combat->IsAttackMovementLocked() && Movement->MovementMode == MOVE_Walking);
		TestTrue(TEXT("Attack lock clears existing velocity"), Movement->Velocity.IsNearlyZero());
		Actor->AddMovementInput(FVector::ForwardVector, 1.f, true);
		Combat->CancelAttack();
		TestTrue(TEXT("Cancellation restores the original movement mode even after repeated lock calls"), Movement->MovementMode == MOVE_Walking);
		TestTrue(TEXT("Recovery clears buffered movement input"), Actor->GetPendingMovementInputVector().IsNearlyZero());
		for (bool bInterrupted : {false, true})
		{
			UAnimMontage* RangedMontage = NewObject<UAnimMontage>(Actor);
			Actor->ActiveRangedMontage = RangedMontage;
			Combat->LockAttackMovement();
			Actor->AddMovementInput(FVector::ForwardVector, 1.f, true);
			TestTrue(TEXT("Ranged montage keeps player and enemy movement disabled"), Combat->IsAttackMovementLocked() && Movement->MovementMode == MOVE_Walking);
			Actor->OnRangedAttackEnded(RangedMontage, bInterrupted);
			TestFalse(TEXT("Ranged completion or interruption clears attack state"), Actor->IsRangedAttacking());
			TestTrue(TEXT("Ranged completion or interruption restores walking"), Movement->MovementMode == MOVE_Walking);
			TestTrue(TEXT("Ranged recovery discards buffered movement"), Actor->GetPendingMovementInputVector().IsNearlyZero());
		}
		Combat->Profile = NewObject<UAscendMeleeProfile>(Actor);
		Combat->Profile->CombatStyle = EAscendCombatProfileStyle::Fighter;
		Combat->Profile->AttackSpeedMultiplier = 2.f;
		TestEqual(TEXT("Combat profile configures double attack speed"), Actor->GetCombatAttackSpeed(), 2.f);
		Combat->Profile->AttackSpeedMultiplier = 0.f;
		TestEqual(TEXT("Invalid profile speed cannot stop the montage indefinitely"), Actor->GetCombatAttackSpeed(), 0.1f);
		UAnimMontage* RangedMontage = NewObject<UAnimMontage>(Actor);
		Actor->ActiveRangedMontage = RangedMontage;
		Actor->bRangedHeavyAttack = true;
		Combat->LockAttackMovement();
		TestFalse(TEXT("Dodge refuses to cancel ranged heavy attack"), Actor->TryInterruptNormalAttack());
		TestTrue(TEXT("Rejected heavy cancellation keeps the movement lock"), Combat->IsAttackMovementLocked() && Movement->MovementMode == MOVE_Walking);
		Actor->bRangedHeavyAttack = false;
		TestTrue(TEXT("Dodge can cancel ranged normal attack"), Actor->TryInterruptNormalAttack());
		TestFalse(TEXT("Dodge removes ranged attack state"), Actor->IsRangedAttacking());
		TestTrue(TEXT("Dodge releases ranged lock before applying movement"), Movement->MovementMode == MOVE_Walking);
		UAscendMeleeAbility* MeleeAbility = NewObject<UAscendMeleeAbility>(Actor);
		Combat->ActiveAbility = MeleeAbility;
		Combat->bHeavyRequested = true;
		Combat->LockAttackMovement();
		TestFalse(TEXT("Dodge refuses to cancel melee heavy attack"), Actor->TryInterruptNormalAttack());
		Combat->bHeavyRequested = false;
		Combat->bQueuedFollowUp = true;
		TestTrue(TEXT("Dodge can cancel melee normal attack"), Actor->TryInterruptNormalAttack());
		TestFalse(TEXT("Dodge removes melee attack state"), Combat->IsAttacking());
		TestFalse(TEXT("Dodge clears buffered melee follow-up attack"), Combat->bQueuedFollowUp);
		TestTrue(TEXT("Dodge releases melee lock before applying movement"), Movement->MovementMode == MOVE_Walking);
	}
	AAscendPlayerController* Controller = World->SpawnActor<AAscendPlayerController>();
	Source->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
	Controller->Possess(Source);
	Controller->bUsingGamepad = true;
	Controller->LockedTarget = Target;
	Target->SetActorLocation(FVector::ZeroVector);
	Target->SetActorRotation(FRotator::ZeroRotator);
	Source->SetActorLocation(FVector(-500,0,0));
	TestTrue(TEXT("A locked finisher can blink to collision-safe space behind its target"), Controller->BlinkBehindLockedTarget(110.f,1200.f));
	TestTrue(TEXT("The blink lands behind the target"), Source->GetActorLocation().Equals(FVector(-110,0,0),2.f));
	TestTrue(TEXT("The blink leaves the attacker facing the target's back"), Source->GetActorForwardVector().Equals(FVector::ForwardVector,.01f));
	Controller->LockedTarget.Reset();
	TestFalse(TEXT("A finisher never guesses a target when explicit lock is absent"), Controller->BlinkBehindLockedTarget(110.f,1200.f));
	Controller->LockedTarget = Target;
	// TeleportTo updates floor state; restore this shared fixture before the existing attack tests.
	Source->SetActorLocation(FVector(-500,0,0));
	Source->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Source->GetCharacterMovement()->StopMovementImmediately();
	Source->MeleeCombat->Profile->CombatStyle = EAscendCombatProfileStyle::Archer;
	Target->SetActorLocation(Source->GetActorLocation() + FVector(0,200,100));
	Source->SetActorRotation(FRotator(0,180,0));
	Controller->FireLightAttack();
	TestTrue(TEXT("Ranged gamepad attack turns the character toward the locked target on the horizontal plane"), Source->GetActorForwardVector().Equals(FVector::RightVector, 0.001f));
	bool bFoundProjectile = false;
	for (TActorIterator<AAscendRangedProjectile> It(World); It; ++It)
	{
		if (It->GetOwner() != Source) { continue; }
		bFoundProjectile = true;
		const auto* ProjectileMovement = It->FindComponentByClass<UProjectileMovementComponent>();
		TestTrue(TEXT("Ranged projectile travels along the character's attack facing"), ProjectileMovement && ProjectileMovement->Velocity.GetSafeNormal().Equals(Source->GetActorForwardVector(), 0.001f));
	}
	TestTrue(TEXT("Ranged attack emits a projectile"), bFoundProjectile);
	UAnimMontage* LockedMontage = NewObject<UAnimMontage>(Source);
	Source->ActiveRangedMontage = LockedMontage;
	Target->SetActorLocation(Source->GetActorLocation() + FVector(200,0,0));
	Controller->PrepareAttackFacing();
	TestTrue(TEXT("Further attacks cannot turn a character while a ranged montage is active"), Source->GetActorForwardVector().Equals(FVector::RightVector, 0.001f));
	Source->TryInterruptNormalAttack();
	Controller->FireHeavyAttack();
	TestTrue(TEXT("A zero-charge tap leaves facing untouched"), Source->GetActorForwardVector().Equals(FVector::RightVector, 0.001f));
	Source->ActiveRangedMontage = LockedMontage;
	Source->bRangedHeavyAttack = false;
	Source->MeleeCombat->LockAttackMovement();
	Controller->GamepadMoveValue = FVector2D(-1,-1);
	const FVector ExpectedDodgeDirection = Controller->GamepadDirectionToWorld(Controller->GamepadMoveValue).GetSafeNormal2D();
	Controller->PerformGamepadDodge();
	TestFalse(TEXT("Movement-directed dodge still cancels ranged normal attack"), Source->IsRangedAttacking());
	const TSharedPtr<FRootMotionSource> DodgeSource = Source->GetCharacterMovement()->GetRootMotionSource(TEXT("GamepadDodge"));
	TestTrue(TEXT("Dodge applies a movement source after releasing the attack lock"), DodgeSource.IsValid());
	if (DodgeSource.IsValid())
	{
		const auto Dodge = StaticCastSharedPtr<FRootMotionSource_ConstantForce>(DodgeSource);
		TestTrue(TEXT("Dodge follows movement input instead of the character's enemy-facing direction"), Dodge->Force.GetSafeNormal().Equals(ExpectedDodgeDirection, 0.001f));
		TestEqual(TEXT("Diagonal input keeps dodge speed constant"), Dodge->Force.Size(), static_cast<double>(Controller->DodgeSpeed));
	}
	Controller->GamepadMoveValue = FVector2D::ZeroVector;
	TestTrue(TEXT("Released stick uses the last movement direction rather than attack facing"), Controller->ResolveDodgeDirection().Equals(ExpectedDodgeDirection, 0.001f));
	Controller->bUsingGamepad = false;
	Source->AddMovementInput(FVector::RightVector, 1.f, true);
	TestTrue(TEXT("Pending movement takes priority over cached dodge direction"), Controller->ResolveDodgeDirection().Equals(FVector::RightVector, 0.001f));
	Source->ConsumeMovementInputVector();
	// Exercise the authored four-part combo with a real animation instance.
	UAscendMeleeProfile* ArcherProfile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Archer_Manny.DA_Archer_Manny"));
	USkeletalMesh* MannyMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	UClass* MannyAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"));
	TestTrue(TEXT("Authored Archer profile contains all four normal attack montages"), ArcherProfile && ArcherProfile->GetRangedStageCount(false) == 4);
	if (ArcherProfile && ArcherProfile->GetRangedStageCount(false) == 4 && MannyMesh && MannyAnimClass)
	{
		Source->MeleeCombat->Profile = ArcherProfile;
		Source->GetMesh()->SetSkeletalMesh(MannyMesh);
		Source->GetMesh()->SetAnimInstanceClass(MannyAnimClass);
		UAnimInstance* Anim = Source->GetMesh()->GetAnimInstance();
		TestNotNull(TEXT("Manny animation instance initializes for combo playback"), Anim);
		Controller->bUsingGamepad = true;
		auto CountShots = [&]()
		{
			int32 Count = 0;
			for (TActorIterator<AAscendRangedProjectile> It(World); It; ++It) { if (It->GetOwner() == Source) { ++Count; } }
			return Count;
		};
		int32 ExpectedShots = CountShots();
		Controller->FireLightAttack();
		for (int32 Index = 0; Anim && Index < 3; ++Index)
		{
			UAnimMontage* ExpectedMontage = ArcherProfile->GetRangedStage(false,Index).Montage;
			TestEqual(FString::Printf(TEXT("Normal combo stage %d plays its distinct authored montage"), Index + 1), Source->ActiveRangedMontage.Get(), ExpectedMontage);
			TestTrue(TEXT("Each combo stage keeps movement disabled"), Source->MeleeCombat->IsAttackMovementLocked() && Source->GetCharacterMovement()->MovementMode == MOVE_Walking);
			TestEqual(TEXT("Pressing attack does not emit before the release notify"), CountShots(), ExpectedShots);
			Controller->FireLightAttack();
			TestTrue(TEXT("A click during a normal attack buffers one follow-up"), Controller->bQueuedRangedAttack);
			TestEqual(TEXT("Buffered input does not restart the active animation"), Source->ActiveRangedMontage.Get(), ExpectedMontage);
			const FVector Timing = UAscendMeleeEditorLibrary::GetRangedTiming(ExpectedMontage);
			FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(ExpectedMontage);
			TestNotNull(TEXT("Each combo stage has an active montage instance"), Instance);
			if (!Instance || Timing.X <= 0 || Timing.Y <= Timing.X) { AddError(TEXT("Combo stage is missing its release/window notifies")); break; }
			const int32 PreviousInstanceID = Instance->GetInstanceID();
			const float Rate = Source->GetCombatAttackSpeed();
			const float ReleaseDelta = (Timing.X - Instance->GetPosition()) / Rate + 0.002f;
			Instance->UpdateWeight(ReleaseDelta);
			Instance->Advance(ReleaseDelta, nullptr, false);
			++ExpectedShots;
			TestEqual(TEXT("The authored release notify emits exactly one shot"), CountShots(), ExpectedShots);
			Source->ReleaseRangedShot(ExpectedMontage);
			TestEqual(TEXT("Duplicate release events cannot emit another shot"), CountShots(), ExpectedShots);
			const float ComboDelta = (Timing.Y - Instance->GetPosition()) / Rate + 0.002f;
			Instance->UpdateWeight(ComboDelta);
			Instance->Advance(ComboDelta, nullptr, false);
			TestEqual(TEXT("A buffered attack advances at the combo window before the old montage ends"), Source->ActiveRangedMontage.Get(), ArcherProfile->GetRangedStage(false,(Index+1)%3).Montage.Get());
			TestTrue(TEXT("Blending between attacks never releases movement"), Source->MeleeCombat->IsAttackMovementLocked() && Source->GetCharacterMovement()->MovementMode == MOVE_Walking);
			Source->OnRangedAttackEnded(ExpectedMontage, true);
			TestTrue(TEXT("The old montage ending cannot unlock the new combo stage"), Source->IsRangedAttacking() && Source->MeleeCombat->IsAttackMovementLocked() && Source->GetCharacterMovement()->MovementMode == MOVE_Walking);
			UAscendRangedNotify* StaleNotify = NewObject<UAscendRangedNotify>();
			FBranchingPointNotifyPayload Payload(Source->GetMesh(), Source->ActiveRangedMontage.Get(), nullptr, PreviousInstanceID);
			StaleNotify->BranchingPointNotify(Payload);
			TestEqual(TEXT("A stale montage instance cannot emit the new stage's shot"), CountShots(), ExpectedShots);
		}
		TestEqual(TEXT("The combo loops back to stage one after the three light stages"), Source->ActiveRangedMontage.Get(), ArcherProfile->GetRangedStage(false,0).Montage.Get());
		Controller->FireLightAttack();
		Source->TryInterruptNormalAttack();
		TestFalse(TEXT("Interruption discards the buffered combo request"), Controller->bQueuedRangedAttack);
		Controller->ExecuteQueuedRangedAttack();
		TestFalse(TEXT("No queued shot restarts after a dodge interruption"), Source->IsRangedAttacking());
		Source->ReleaseRangedShot(ArcherProfile->GetRangedStage(false,0).Montage);
		TestEqual(TEXT("Cancelling before release prevents the pending shot"), CountShots(), ExpectedShots);
		TestTrue(TEXT("Cancelling the combo restores walking"), Source->GetCharacterMovement()->MovementMode == MOVE_Walking);
		Controller->FireLightAttack();
		Controller->FireLightAttack();
		Anim->Montage_SetPosition(Source->ActiveRangedMontage.Get(), UAscendMeleeEditorLibrary::GetRangedTiming(Source->ActiveRangedMontage.Get()).Z + .01f);
		Controller->QueuedRangedExpiresAt = World->GetTimeSeconds() - .01;
		Controller->ExecuteQueuedRangedAttack();
		TestFalse(TEXT("Expired input is discarded instead of firing an unwanted follow-up"), Controller->bQueuedRangedAttack);
		TestEqual(TEXT("Expiring input leaves the current attack playing"), Source->ActiveRangedMontage.Get(), ArcherProfile->GetRangedStage(false,0).Montage.Get());
		Source->TryInterruptNormalAttack();
		Controller->FireHeavyAttack(0.5f);
		TestEqual(TEXT("Heavy attack uses its own montage"), Source->ActiveRangedMontage.Get(), ArcherProfile->BowReleaseMontage.Get());
		TestFalse(TEXT("Heavy timing is independent of normal combo montages"), ArcherProfile->RangedLightMontages.Contains(ArcherProfile->BowReleaseMontage));
		TestEqual(TEXT("Heavy attack waits for its release event"), CountShots(), ExpectedShots);
		if (FAnimMontageInstance* HeavyInstance = Anim->GetActiveInstanceForMontage(ArcherProfile->BowReleaseMontage))
		{
			const float HeavyRelease = UAscendMeleeEditorLibrary::GetRangedTiming(ArcherProfile->BowReleaseMontage).X;
			const float Delta = HeavyRelease / Source->GetCombatAttackSpeed() + .002f;
			HeavyInstance->UpdateWeight(Delta);
			HeavyInstance->Advance(Delta, nullptr, false);
			++ExpectedShots;
			TestEqual(TEXT("Heavy release emits one arrow"), CountShots(), ExpectedShots);
			Source->ReleaseRangedShot(ArcherProfile->BowReleaseMontage);
			TestEqual(TEXT("Heavy release cannot emit duplicate arrows"), CountShots(), ExpectedShots);
			bool FoundPiercingArrow = false;
			for (TActorIterator<AAscendRangedProjectile> It(World); It; ++It)
			{
				if (It->GetOwner() == Source && It->bPierceEnemies)
				{
				 FoundPiercingArrow = true;
				 TestNotNull(TEXT("Heavy shot uses a projectile body DA"),It->ProjectileProfile.Get());
				 TestEqual(TEXT("Deferred release assigns the selected projectile DA"),It->ProjectileProfile.Get(),ArcherProfile->RangedHeavyAttack.ProjectileProfile.Get());
				 if (It->ProjectileProfile)
				 {
				  TestTrue(TEXT("Arrow mesh comes from the projectile DA"),It->VisualMesh->GetStaticMesh()==It->ProjectileProfile->Mesh);
				  TestTrue(TEXT("Body transform is independent of charged collision radius"),It->VisualMesh->GetRelativeTransform().Equals(It->ProjectileProfile->MeshTransform,.001f));
				 }
				}
			}
			TestTrue(TEXT("Configured heavy attack emits a piercing arrow"), FoundPiercingArrow);
		}
		else { AddError(TEXT("Heavy montage did not initialize")); }
		Anim->Montage_Stop(0.f, ArcherProfile->BowReleaseMontage);
		Source->OnRangedAttackEnded(ArcherProfile->BowReleaseMontage, true);
		// Apply the actual fourth-stage root delta through character physics.
		const FAnimExtractContext ExtractContext;
		const FTransform RootDelta = ArcherProfile->GetRangedStage(false,3).Montage->ExtractRootMotionFromTrackRange(0.f, 1.5f, ExtractContext);
		TestTrue(TEXT("Archer roll retains authored root displacement"), RootDelta.GetTranslation().Size2D() > 50.f);
		auto* Movement = Source->GetCharacterMovement();
		Movement->RemoveRootMotionSource(TEXT("GamepadDodge"));
        Movement->SetMovementMode(MOVE_Flying);
		Source->MeleeCombat->LockAttackMovement();
		const FVector BeforeRootMotion = Source->GetActorLocation();
		Movement->RootMotionParams.Set(RootDelta);
		CastChecked<UAscendCharacterMovementComponent>(Movement)->PerformMovement(0.1f);
		TestTrue(TEXT("Attack root motion moves the capsule instead of only the mesh"), FVector::Dist2D(BeforeRootMotion, Source->GetActorLocation()) > 50.f);
		Source->MeleeCombat->UnlockAttackMovement();
	}
	// Real melee ability: early input must advance at the strike boundary while
	// the same ability/lock survives, and retired montage callbacks stay harmless.
	UAscendMeleeProfile* SaberProfile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
	TestTrue(TEXT("Saber has four authored combo stages"), SaberProfile && SaberProfile->LightAttacks.Num() == 4);
	if (SaberProfile && SaberProfile->LightAttacks.Num() == 4 && MannyMesh && MannyAnimClass)
	{
		AAscendEnemyCharacter* Fighter = World->SpawnActor<AAscendEnemyCharacter>(FVector(-5000,0,500), FRotator::ZeroRotator);
		auto* Combat = Fighter->MeleeCombat.Get();
		Combat->Character = Fighter;
		Fighter->GetMesh()->SetSkeletalMesh(MannyMesh);
		Fighter->GetMesh()->SetAnimInstanceClass(MannyAnimClass);
		Combat->Profile = DuplicateObject<UAscendMeleeProfile>(SaberProfile, Fighter);
		// This legacy loop checks the four logical combo ordinals; the dedicated
		// Saber test covers the three separate presses within light ordinal three.
		Combat->Profile->LightThirdFollowUps.Empty();
		// Exercise the generic looping route here; MixedCombo separately verifies
		// Saber's terminal light-to-heavy priority and redundant light presses.
		Combat->Profile->bPrioritizeLightFourthHeavyFollowUp = false;
		Combat->CreateWeapon();
		auto* AuthoredSword = Cast<UStaticMeshComponent>(Combat->WeaponVisual);
		const UStaticMesh* KatanaSword = LoadObject<UStaticMesh>(nullptr,
			TEXT("/Game/ArtAsset/Animations/Katana_Animations/Demo/Mannequin_UE4/Character/Mesh/Katana_sword.Katana_sword"));
		TestTrue(TEXT("Saber equips the authored Katana instead of the old sword or procedural fallback"),
			AuthoredSword && KatanaSword && SaberProfile->WeaponAttachments.Num() == 1 && AuthoredSword->GetStaticMesh() == KatanaSword);
		if (AuthoredSword)
		{
			const FTransform Blade = Combat->GetBladeTransform();
			TestTrue(TEXT("Blade collision follows the Katana's authored local Z axis"),
				Blade.GetRotation().GetAxisX().Equals(AuthoredSword->GetComponentQuat().GetAxisZ(), .001f));
			TestTrue(TEXT("Blade center matches the Katana's guard-to-tip trace"),
				Blade.GetLocation().Equals(AuthoredSword->GetComponentTransform().TransformPosition(FVector(0,0,50)), .01f));
		}
		Fighter->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Fighter->GetAbilitySystemComponent()->InitAbilityActorInfo(Fighter, Fighter);
		TestTrue(TEXT("Real Saber ability activates"), Combat->RequestAttack());
		UAscendMeleeAbility* ComboAbility = Combat->ActiveAbility.Get();
		UAnimInstance* Anim = Fighter->GetMesh()->GetAnimInstance();
		for (int32 Stage = 0; ComboAbility && Stage < 4; ++Stage)
		{
			UAnimMontage* OldMontage = Combat->CurrentAttack.Montage;
			TestEqual(TEXT("Correct melee stage plays"), OldMontage, SaberProfile->LightAttacks[Stage].Montage.Get());
			TestTrue(TEXT("Front-loaded repeated presses are buffered"), Combat->RequestAttack() && Combat->RequestAttack());
			Combat->TryAdvanceCombo();
			TestEqual(TEXT("Early input does not skip the strike"), Combat->CurrentAttack.Montage.Get(), OldMontage);
			FAnimMontageInstance* OldInstance = Anim->GetActiveInstanceForMontage(OldMontage);
			TestNotNull(TEXT("Melee montage instance is active"), OldInstance);
			if (!OldInstance) { break; }
			const float OpenTime = Combat->GetComboTransitionTime();
			// The second Katana light clip is short: its preserved hit window ends at 56%.
			TestTrue(TEXT("Combo opens with recovery still available to skip"), OpenTime <= OldMontage->GetPlayLength() - .04f);
			OldInstance->SetPosition(OpenTime + .01f);
			Combat->TryAdvanceCombo();
			TestEqual(TEXT("Combo immediately replaces recovery with next montage"), Combat->CurrentAttack.Montage.Get(), SaberProfile->LightAttacks[(Stage + 1) % 4].Montage.Get());
			TestTrue(TEXT("Combo preserves active ability and movement lock"), Combat->ActiveAbility.Get() == ComboAbility && Combat->IsAttackMovementLocked());
			TestFalse(TEXT("One buffered press cannot trigger multiple stages"), Combat->bQueuedFollowUp);
			TestFalse(TEXT("Retired montage cannot end the new ability"), OldInstance->OnMontageEnded.IsBound() || OldInstance->OnMontageBlendingOutStarted.IsBound());
		}
		if (Combat->IsAttacking())
		{
			UAnimMontage* Current = Combat->CurrentAttack.Montage;
			Combat->RequestAttack();
			Combat->QueuedFollowUpExpiresAt = World->GetTimeSeconds() - .01;
			Anim->Montage_SetPosition(Current, Combat->GetComboTransitionTime() + .01f);
			Combat->TryAdvanceCombo();
			TestEqual(TEXT("Expired input does not cause an unwanted follow-up"), Combat->CurrentAttack.Montage.Get(), Current);
			Combat->RequestAttack();
			TestTrue(TEXT("Dodge cancels a real buffered melee combo"), Fighter->TryInterruptNormalAttack());
			TestFalse(TEXT("Dodge clears ability, buffer and movement lock"), Combat->IsAttacking() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked());
		}
		// A stage whose window opens later than the buffer duration must still deliver
		// the press: the buffer is re-armed until that window opens.
		TestTrue(TEXT("A new swing starts after the dodge"), Combat->RequestAttack());
		if (Combat->IsAttacking())
		{
			const float SavedBufferDuration = Combat->Profile->MeleeInputBufferDuration;
			Combat->Profile->MeleeInputBufferDuration = .05f; // Deliberately shorter than the wind-up.
			UAnimMontage* SlowStage = Combat->CurrentAttack.Montage;
			const float SlowOpenTime = Combat->GetComboTransitionTime();
			Anim->Montage_SetPosition(SlowStage, FMath::Max(SlowOpenTime - .3f, 0.f));
			TestTrue(TEXT("A press during the wind-up is buffered"), Combat->RequestAttack() && Combat->bQueuedFollowUp);
			Combat->QueuedFollowUpExpiresAt = World->GetTimeSeconds() - .01; // As if the press had already expired.
			Combat->TryAdvanceCombo();
			TestEqual(TEXT("A closed window holds the press instead of dropping it"), Combat->CurrentAttack.Montage.Get(), SlowStage);
			TestTrue(TEXT("The held press is still buffered while the window is closed"), Combat->bQueuedFollowUp);
			Anim->Montage_SetPosition(SlowStage, SlowOpenTime + .01f);
			Combat->TryAdvanceCombo();
			TestTrue(TEXT("The held press advances the combo once its window opens"), Combat->CurrentAttack.Montage.Get() != SlowStage);
			Combat->Profile->MeleeInputBufferDuration = SavedBufferDuration;
		}
		// An external montage replaces the swing as an interrupt rather than a cancel;
		// the buffered press must not survive it as an unwanted follow-up swing.
		if (Combat->IsAttacking())
		{
			UAnimMontage* Interrupter = nullptr;
			for (const FAscendMeleeAttack& Stage : SaberProfile->LightAttacks)
			{
				if (Stage.Montage && Stage.Montage != Combat->CurrentAttack.Montage) { Interrupter = Stage.Montage; break; }
			}
			TestNotNull(TEXT("Another montage exists to interrupt the swing"), Interrupter);
			if (Interrupter)
			{
				TestTrue(TEXT("A press is buffered before the interrupting montage"), Combat->RequestAttack() && Combat->bQueuedFollowUp);
				Anim->Montage_Play(Interrupter, 1.f);
				TestFalse(TEXT("An interrupting montage clears the buffered follow-up"), Combat->bQueuedFollowUp);
				TestFalse(TEXT("An interrupting montage releases the melee attack state"), Combat->IsAttacking());
				TestFalse(TEXT("An interrupting montage releases the movement lock"), Combat->IsAttackMovementLocked());
				TestFalse(TEXT("An interrupting montage closes the damage window"), Combat->IsDamageWindowOpen());
			}
		}
		// The heavy attack is a chain of its own stages on the profile and follows the same
		// input buffering, window and finisher rules as the light combo.
		const TArray<FAscendMeleeAttack> HeavyStages = SaberProfile->HeavyAttacks;
		TestEqual(TEXT("The Saber profile authors four heavy combo stages"), HeavyStages.Num(), 4);
		for (const FAscendMeleeAttack& HeavyStage : HeavyStages)
		{
			TestNotNull(TEXT("A heavy combo stage has a montage"), HeavyStage.Montage.Get());
			if (HeavyStage.Montage)
			{
				TestEqual(TEXT("A heavy combo stage has exactly one hit window"), UAscendMeleeEditorLibrary::GetMeleeWindowCount(HeavyStage.Montage), 1);
				TestEqual(TEXT("A heavy combo stage keeps the authored damage"), HeavyStage.Damage > 0.f, true);
			}
		}
		if (HeavyStages.Num() == 4)
		{
			for (int32 Stage=0; Stage<HeavyStages.Num(); ++Stage)
			{
				TestEqual(TEXT("Only the final heavy stage enables target reposition"), HeavyStages[Stage].bBlinkBehindLockedTarget, Stage==3);
				TestEqual(TEXT("Only the final heavy montage owns the blink timing notify"), UAscendMeleeEditorLibrary::GetMeleeBlinkNotifyCount(HeavyStages[Stage].Montage), Stage==3 ? 1 : 0);
			}
			Combat->Profile->HeavyAttacks = HeavyStages;
			TestTrue(TEXT("A heavy request starts the heavy chain"), Combat->RequestAttack(true));
			TestTrue(TEXT("The running chain reports itself as heavy"), Combat->IsHeavyAttacking());
			TestEqual(TEXT("The heavy chain starts on its first stage"), Combat->CurrentAttack.Montage.Get(), HeavyStages[0].Montage.Get());
			UAnimMontage* HeavyFirstStage = Combat->CurrentAttack.Montage;
			TestTrue(TEXT("A repeated heavy press is buffered"), Combat->RequestAttack(true) && Combat->bQueuedFollowUp);
			Combat->TryAdvanceCombo();
			TestEqual(TEXT("An early heavy press does not skip the strike"), Combat->CurrentAttack.Montage.Get(), HeavyFirstStage);
			FAnimMontageInstance* HeavyInstance = Anim->GetActiveInstanceForMontage(HeavyFirstStage);
			TestNotNull(TEXT("The heavy montage instance is active"), HeavyInstance);
			if (HeavyInstance)
			{
				HeavyInstance->SetPosition(Combat->GetComboTransitionTime() + .01f);
				Combat->TryAdvanceCombo();
				TestEqual(TEXT("The heavy chain advances to its second stage"), Combat->CurrentAttack.Montage.Get(), HeavyStages[1].Montage.Get());
				TestFalse(TEXT("Advancing the heavy chain consumes the buffered press"), Combat->bQueuedFollowUp);
				TestTrue(TEXT("The heavy chain keeps the ability and movement lock"), Combat->IsAttacking() && Combat->IsAttackMovementLocked() && Combat->IsHeavyAttacking());
			}
			TestTrue(TEXT("Saber accepts light as the next kind during a heavy stage"), Combat->RequestAttack(false));
			TestTrue(TEXT("The light follow-up is buffered without changing the current heavy stage"), Combat->bQueuedFollowUp && !Combat->bQueuedHeavy && Combat->IsHeavyAttacking());
			TestTrue(TEXT("Dodge cancels a Saber heavy chain and clears its queued light follow-up"),
				Fighter->TryInterruptNormalAttack() && !Combat->IsAttacking() && !Combat->bQueuedFollowUp &&
				!Combat->IsAttackMovementLocked() && !Combat->IsDamageWindowOpen());

			// The last heavy stage is the finisher, exactly like the light chain.
			Combat->CancelAttack();
			Combat->ComboIndex = HeavyStages.Num() - 1;
			Combat->bLastAttackWasHeavy = true;
			TestTrue(TEXT("The heavy chain can start on its final stage"), Combat->RequestAttack(true));
			TestTrue(TEXT("The final heavy stage is the finisher"), Combat->bCurrentAttackIsFinisher && Combat->IsHeavyAttacking());

			// Cancelling resets the string regardless of which kind is pressed afterwards.
			Combat->CancelAttack();
			TestTrue(TEXT("A light chain starts again after the heavy chain"), Combat->RequestAttack(false));
			TestFalse(TEXT("The restarted chain is a light attack"), Combat->IsHeavyAttacking());
			TestEqual(TEXT("Switching chains restarts at the light first stage"), Combat->CurrentAttack.Montage.Get(), SaberProfile->LightAttacks[0].Montage.Get());
			Combat->CancelAttack();

			// An external interruption drops mixed buffered input and resets the ordinal.
			// A montage that replaces the swing ends the ability the same way a finished
			// swing does; this world cannot advance montages itself, so drive that path.
			Combat->CancelAttack();
			Combat->bLastAttackWasHeavy = false;
			Combat->ComboIndex = 0;
			TestTrue(TEXT("A heavy swing starts before the release check"), Combat->RequestAttack(true));
			TestTrue(TEXT("A light press during a heavy chain is accepted"), Combat->RequestAttack(false));
			TestTrue(TEXT("The cross-kind press is buffered before interruption"), Combat->bQueuedFollowUp);
			Anim->Montage_Play(SaberProfile->LightAttacks[0].Montage, 1.f);
			TestFalse(TEXT("A released heavy chain clears the melee attack state"), Combat->IsAttacking());
			TestFalse(TEXT("A released heavy chain clears the movement lock"), Combat->IsAttackMovementLocked());
			TestTrue(TEXT("A light swing starts after the heavy chain is released"), Combat->RequestAttack(false));
			TestFalse(TEXT("The swing after a released heavy chain is a light chain"), Combat->IsHeavyAttacking());
			TestEqual(TEXT("The light chain after a heavy chain starts on its first stage"), Combat->CurrentAttack.Montage.Get(), SaberProfile->LightAttacks[0].Montage.Get());
			Combat->CancelAttack();

			// The same must hold after the chain advanced through ContinueAttack, which swaps
			// the montage task mid-swing.
			Combat->bLastAttackWasHeavy = true;
			Combat->ComboIndex = 0;
			TestTrue(TEXT("A heavy swing starts for the advanced release check"), Combat->RequestAttack(true));
			UAnimMontage* AdvancedFirst = Combat->CurrentAttack.Montage;
			TestTrue(TEXT("The advanced release check buffers a heavy press"), Combat->RequestAttack(true));
			if (FAnimMontageInstance* AdvancedInstance = Anim->GetActiveInstanceForMontage(AdvancedFirst))
			{
				AdvancedInstance->SetPosition(Combat->GetComboTransitionTime() + .01f);
				Combat->TryAdvanceCombo();
			}
			TestTrue(TEXT("The advanced release check reached a second stage"), Combat->CurrentAttack.Montage != AdvancedFirst);
			Anim->Montage_Play(SaberProfile->LightAttacks[0].Montage, 1.f);
			TestFalse(TEXT("An advanced heavy chain releases the ability when its swing is replaced"), Combat->IsAttacking());
			TestTrue(TEXT("A light swing starts after the advanced heavy chain"), Combat->RequestAttack(false));
			TestEqual(TEXT("The light chain after an advanced heavy chain starts on its first stage"), Combat->CurrentAttack.Montage.Get(), SaberProfile->LightAttacks[0].Montage.Get());
			Combat->CancelAttack();
		}
		Fighter->Destroy();
	}
	if (ArcherProfile && ArcherProfile->WeaponAttachments.Num() == 2 && MannyMesh && MannyAnimClass)
	{
		Source->MeleeCombat->CreateWeapon();
		auto* Bow = Cast<USkeletalMeshComponent>(Source->MeleeCombat->WeaponVisual);
		TestTrue(TEXT("Archer equips the pack skeletal bow on its left hand"), Bow && Bow->GetSkeletalMeshAsset() == ArcherProfile->WeaponAttachments[0].SkeletalMesh && Bow->GetAttachSocketName() == TEXT("hand_l"));
		TArray<UStaticMeshComponent*> Accessories;
		Source->GetComponents(Accessories);
		TestTrue(TEXT("Archer equips the pack quiver on its torso"), Accessories.ContainsByPredicate([ArcherProfile](const UStaticMeshComponent* Mesh) { return Mesh->GetStaticMesh() == ArcherProfile->WeaponAttachments[1].StaticMesh && Mesh->GetAttachSocketName() == TEXT("spine_03"); }));
	}
	else { AddError(TEXT("Archer weapon DA must contain its bow and quiver")); }
	// Sweep a fast arrow through two narrow enemies and into a wall.
	World->SetBegunPlay(true);
	for (AAscendEnemyCharacter* Enemy : {Target, Ally})
	{
		Enemy->GetCapsuleComponent()->SetCapsuleSize(8,20);
		Enemy->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Enemy->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
		Enemy->GetCapsuleComponent()->SetGenerateOverlapEvents(true);
		Enemy->GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Block);
		UAbilitySystemComponent* EnemyASC = Enemy->GetAbilitySystemComponent();
		EnemyASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy));
		Enemy->DispatchBeginPlay();
		EnemyASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 100.f);
		EnemyASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);
	}
	Target->SetActorLocation(FVector(-300,2000,0));
	Ally->SetActorLocation(FVector(-150,2000,0));
	AActor* Wall = World->SpawnActor<AActor>(FVector(-50,2000,0), FRotator::ZeroRotator);
	UBoxComponent* WallBox = NewObject<UBoxComponent>(Wall);
	Wall->SetRootComponent(WallBox);
	WallBox->SetBoxExtent(FVector(10,100,100));
	WallBox->SetCollisionProfileName(TEXT("BlockAll"));
	WallBox->RegisterComponent();
	Wall->SetActorLocation(FVector(-50,2000,0));
	FActorSpawnParameters ArrowParams;
	ArrowParams.Owner = Source;
	ArrowParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAscendRangedProjectile* Arrow = World->SpawnActor<AAscendRangedProjectile>(FVector(-500,2000,0), FRotator::ZeroRotator, ArrowParams);
	Arrow->DispatchBeginPlay();
	Arrow->InitializeProjectile(FVector::ForwardVector, 7.f, 4000.f, 5.f, true);
	Arrow->ProjectileMovement->TickComponent(.07f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Piercing the first enemy keeps the arrow moving"), Arrow->PiercedActors.Contains(Target) && !Arrow->bHasImpacted && !Arrow->ProjectileMovement->Velocity.IsNearlyZero());
	const int32 HitCount = Arrow->PiercedActors.Num();
	const float HealthAfterFirstHit = Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
	TestEqual(TEXT("Piercing arrow applies configured damage"), HealthAfterFirstHit, 93.f);
	Arrow->OnProjectileOverlap(Arrow->CollisionComponent, Target, Target->GetCapsuleComponent(), 0, false, FHitResult());
	TestEqual(TEXT("Repeated overlap does not register an enemy twice"), Arrow->PiercedActors.Num(), HitCount);
	TestEqual(TEXT("Repeated overlap does not damage an enemy twice"), Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), HealthAfterFirstHit);
	Arrow->ProjectileMovement->TickComponent(.13f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Fast piercing arrow hits both enemies before the wall"), Arrow->PiercedActors.Contains(Target) && Arrow->PiercedActors.Contains(Ally));
	TestTrue(TEXT("World geometry stops the piercing arrow"), Arrow->bHasImpacted && Arrow->IsActorBeingDestroyed());
	Controller->UnPossess();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif


