#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Player/AscendPlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFighterProfileTest, "Ascend.Combat.Fighter.Profile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendFighterProfileTest::RunTest(const FString& Parameters)
{
	UAscendMeleeProfile* Profile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Fighter_Manny.DA_Fighter_Manny"));
	TestNotNull(TEXT("The Fighter profile loads"), Profile);
	if (!Profile) { return false; }

	TestEqual(TEXT("The Fighter is its own combat archetype"), static_cast<int32>(Profile->CombatStyle), static_cast<int32>(EAscendCombatProfileStyle::Fighter));
	TestTrue(TEXT("The Fighter style counts as melee"), UAscendMeleeProfile::IsMeleeStyle(Profile->CombatStyle));
	TestFalse(TEXT("The Archer style stays ranged"), UAscendMeleeProfile::IsMeleeStyle(EAscendCombatProfileStyle::Archer));
	TestNotNull(TEXT("The Fighter anim blueprint is assigned"), Profile->LocomotionAnimClass.Get());
	TestEqual(TEXT("Combo_05 authors four light stages"), Profile->LightAttacks.Num(), 4);
	TestEqual(TEXT("Combo_02 authors four heavy stages"), Profile->HeavyAttacks.Num(), 4);
	for (const FAscendMeleeAttack& Attack : Profile->LightAttacks)
	{
		TestNotNull(TEXT("A light stage carries a montage"), Attack.Montage.Get());
		TestTrue(TEXT("A light stage deals damage"), Attack.Damage > 0.f);
	}
	for (const FAscendMeleeAttack& Attack : Profile->HeavyAttacks)
	{
		TestNotNull(TEXT("A heavy stage carries a montage"), Attack.Montage.Get());
		TestTrue(TEXT("A heavy stage deals damage"), Attack.Damage > 0.f);
	}
	TestEqual(TEXT("The dodge authors eight directions plus the wrap"), Profile->Dodge.Directional.Num(), 9);
	TestNotNull(TEXT("The dodge keeps its run hand-off"), Profile->Dodge.ToRun.Get());
	for (const TObjectPtr<UAnimMontage>& DodgeMontage : Profile->Dodge.Directional)
	{
		TestNotNull(TEXT("Every dodge direction has a montage"), DodgeMontage.Get());
	}
	TestNotNull(TEXT("The idle to combat transition is authored"), Profile->IdleToCombat.Get());
	TestTrue(TEXT("The Fighter stays in its combat stance"), Profile->bAlwaysCombatPose);

	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("FighterWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	WorldContext.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetBegunPlay(true);

	// The dodge clip index is the whole contract between the profile's authored order and the
	// controller's dodge direction: 0 = back, 2 = left, 4 = front, 6 = right, 8 = back again.
	AAscendCharacterBase* Avatar = World->SpawnActor<AAscendCharacterBase>(FVector::ZeroVector, FRotator::ZeroRotator);
	TestEqual(TEXT("A forward dodge uses the front clip"), Avatar->ResolveDodgeClipIndex(FVector::ForwardVector), 4);
	TestEqual(TEXT("A right dodge uses the right clip"), Avatar->ResolveDodgeClipIndex(FVector::RightVector), 6);
	TestEqual(TEXT("A left dodge uses the left clip"), Avatar->ResolveDodgeClipIndex(FVector::LeftVector), 2);
	TestEqual(TEXT("A back dodge uses the back clip"), Avatar->ResolveDodgeClipIndex(FVector::BackwardVector), 8);
	TestEqual(TEXT("A front-left dodge uses the 45 degree clip"), Avatar->ResolveDodgeClipIndex(FVector(1, -1, 0)), 3);
	TestEqual(TEXT("A back-right dodge uses the 45 degree clip"), Avatar->ResolveDodgeClipIndex(FVector(-1, 1, 0)), 7);

	// The Fighter style must reach the shared melee component, which the Saber path used to own.
	USkeletalMesh* MannyMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	UClass* MannyAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"));
	TestNotNull(TEXT("The Manny mesh loads"), MannyMesh);
	if (MannyMesh && MannyAnimClass)
	{
		AAscendEnemyCharacter* Fighter = World->SpawnActor<AAscendEnemyCharacter>(FVector(300, 0, 0), FRotator::ZeroRotator);
		Fighter->GetMesh()->SetSkeletalMesh(MannyMesh);
		Fighter->GetMesh()->SetAnimInstanceClass(MannyAnimClass);
		Fighter->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Fighter->GetAbilitySystemComponent()->InitAbilityActorInfo(Fighter, Fighter);
		Fighter->MeleeCombat->Character = Fighter;
		Fighter->MeleeCombat->Profile = Profile;
		TestTrue(TEXT("A Fighter profile can start a light swing"), Fighter->MeleeCombat->RequestAttack(false));
		TestEqual(TEXT("The Fighter light chain opens on Combo_05"), Fighter->MeleeCombat->CurrentAttack.Montage.Get(), Profile->LightAttacks[0].Montage.Get());
		Fighter->MeleeCombat->CancelAttack();
		Fighter->MeleeCombat->ComboIndex = 0;
		Fighter->MeleeCombat->bLastAttackWasHeavy = false;
		TestTrue(TEXT("A Fighter profile can start a heavy swing"), Fighter->MeleeCombat->RequestAttack(true));
		TestEqual(TEXT("The Fighter heavy chain opens on Combo_02"), Fighter->MeleeCombat->CurrentAttack.Montage.Get(), Profile->HeavyAttacks[0].Montage.Get());
		TestTrue(TEXT("The heavy chain reports itself as heavy"), Fighter->MeleeCombat->IsHeavyAttacking());
		Fighter->MeleeCombat->CancelAttack();
		// The punch box hangs off the hand and is sized like an arm, not like a fist: 70 x 44 cm,
		// which is the range the character can actually reach without a weapon.
		TestTrue(TEXT("The Fighter keeps an arm-sized reach on the hand"),
			Profile->WeaponBone == TEXT("hand_r") && Profile->BladeLength >= 50.f && Profile->BladeLength <= 120.f &&
			Profile->HitHalfWidth >= 15.f);

		// Two-handed: the same box is swept on the off hand as well, so a left hook connects even
		// when the right fist is nowhere near the target.
		TestEqual(TEXT("The Fighter punches with the off hand too"), Profile->OffhandBone, FName(TEXT("hand_l")));
		if (UAnimInstance* PoseAnim = Fighter->GetMesh()->GetAnimInstance()) { PoseAnim->UpdateAnimation(0.02f, false); }
		Fighter->GetMesh()->RefreshBoneTransforms();
		UAscendMeleeCombatComponent::FAscendDamageBoxTransforms Boxes;
		Fighter->MeleeCombat->GetDamageBoxTransforms(Boxes);
		TestEqual(TEXT("A two-handed style sweeps one damage box per fist"), Boxes.Num(), 2);
		if (Boxes.Num() == 2)
		{
			TestTrue(TEXT("The two boxes sit on different hands"),
				FVector::Dist(Boxes[0].GetLocation(), Boxes[1].GetLocation()) > 10.f);
			for (const FTransform& Box : Boxes)
			{
				TestTrue(TEXT("Each box reaches out from the body, not through it"),
					FVector::Dist(Box.GetLocation(), Fighter->GetActorLocation()) > Profile->BladeLength * .5f);
			}
		}
		// Weapon styles stay single-handed: the sword owns the damage volume, not a fist.
		const UAscendMeleeProfile* SaberProfile = LoadObject<UAscendMeleeProfile>(nullptr,
			TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
		TestTrue(TEXT("A weapon style keeps its off hand empty"), SaberProfile && SaberProfile->OffhandBone.IsNone());

		// Both boxes really sweep: a body parked on each fist is found by that box's own sweep, using
		// the same routine the runtime calls once per box, so a left hook cannot silently skip damage.
		for (const FTransform& Box : Boxes)
		{
			AAscendEnemyCharacter* Standing = World->SpawnActor<AAscendEnemyCharacter>(Box.GetLocation(), FRotator::ZeroRotator);
			TArray<FHitResult> Hits;
			UAscendMeleeCombatComponent::SweepBlade(World, Box, Box,
				FVector(Profile->BladeLength * .5f, Profile->HitHalfWidth, Profile->HitHalfWidth), Fighter, Hits);
			TestTrue(TEXT("A body standing on a fist box is swept by that box"),
				Hits.ContainsByPredicate([Standing](const FHitResult& Hit) { return Hit.GetActor() == Standing; }));
		}

		// A dodge must actually move the character: the displacement is the controller's root
		// motion source, exactly as the Saber does it, while the clip only supplies the pose.
		AAscendPlayerController* Controller = World->SpawnActor<AAscendPlayerController>();
		Controller->Possess(Fighter);
		Controller->bUsingGamepad = true;
		Controller->GamepadMoveValue = FVector2D(0.f, 1.f);
		Fighter->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Controller->PerformGamepadDodge();
		const TSharedPtr<FRootMotionSource> DodgeSource = Fighter->GetCharacterMovement()->GetRootMotionSource(TEXT("GamepadDodge"));
		TestTrue(TEXT("A Fighter dodge applies a movement source"), DodgeSource.IsValid());
		if (DodgeSource.IsValid())
		{
			const auto Dodge = StaticCastSharedPtr<FRootMotionSource_ConstantForce>(DodgeSource);
			TestTrue(TEXT("The dodge source lasts as long as the profile asks"), FMath::IsNearlyEqual(Dodge->Duration, Profile->Dodge.Duration, .01f));
			TestTrue(TEXT("The dodge source carries the profile's speed"), FMath::IsNearlyEqual(Dodge->Force.Size(), Profile->Dodge.Speed, 1.f));
			TestTrue(TEXT("The dodge travels a real distance"), Dodge->Force.Size() * Dodge->Duration > 200.f);
		}
		UAnimInstance* FighterAnim = Fighter->GetMesh()->GetAnimInstance();
		const bool bDodgePlaying = FighterAnim && Profile->Dodge.Directional[0] && FighterAnim->Montage_IsPlaying(Profile->Dodge.Directional[4].Get());
		TestTrue(TEXT("A Fighter dodge plays the forward clip for a forward dodge"), bDodgePlaying);
	}

	// Melee magnetism: a fresh swing snaps the character to a standoff in front of a target inside
	// the profile's range, and leaves them alone when the target is out of it.
	TestTrue(TEXT("The Fighter authors a melee magnet range"), Profile->MeleeMagnetRange > 0.f);
	AAscendCharacterBase* Attacker = World->SpawnActor<AAscendCharacterBase>(FVector(0, -400, 0), FRotator(0, 65, 0));
	Attacker->MeleeCombat->Profile = Profile;
	AAscendEnemyCharacter* MagnetVictim = World->SpawnActor<AAscendEnemyCharacter>(FVector(0, -150, 0), FRotator(0, 180, 0));
	AAscendPlayerController* MagnetController = World->SpawnActor<AAscendPlayerController>();
	MagnetController->Possess(Attacker);
	const FVector StartLocation = Attacker->GetActorLocation();
	const FVector ToVictim = (MagnetVictim->GetActorLocation() - StartLocation).GetSafeNormal2D();
	const float StartGap = FVector::Dist2D(StartLocation, MagnetVictim->GetActorLocation());
	MagnetController->PrepareAttackFacing();
	TestTrue(TEXT("Melee magnetism faces the target immediately"), Attacker->GetActorForwardVector().Equals(ToVictim, .02f));
	// Facing is picked before the swing, the dash is applied after it: starting an attack locks
	// movement and re-arms montage root motion, which would swallow a dash applied any earlier.
	TestTrue(TEXT("The swing picks the magnet target before it starts"), MagnetController->PendingMagnetTarget.IsValid());
	TestTrue(TEXT("Facing alone does not move the character"),
		!Attacker->GetCharacterMovement()->GetRootMotionSource(TEXT("MeleeMagnet")).IsValid());
	MagnetController->ApplyPendingMagnetDash();
	const TSharedPtr<FRootMotionSource> DashSource = Attacker->GetCharacterMovement()->GetRootMotionSource(TEXT("MeleeMagnet"));
	TestTrue(TEXT("Melee magnetism dashes instead of teleporting"), DashSource.IsValid());
	TestTrue(TEXT("The dash leaves the character in place until it runs"), Attacker->GetActorLocation().Equals(StartLocation, 1.f));
	if (DashSource.IsValid())
	{
		const auto Dash = StaticCastSharedPtr<FRootMotionSource_ConstantForce>(DashSource);
		const float ExpectedTravel = FMath::Max(StartGap - Profile->MeleeMagnetStopDistance, 0.f);
		TestTrue(TEXT("The magnet dash lasts the configured time"), FMath::IsNearlyEqual(Dash->Duration, Profile->MeleeMagnetDashDuration, .01f));
		TestTrue(TEXT("The magnet dash runs toward the target"), Dash->Force.GetSafeNormal().Equals(ToVictim, .01f));
		// Force times duration is exactly the gap that is left after the standoff distance.
		TestTrue(TEXT("The magnet dash covers the gap down to the standoff"), FMath::IsNearlyEqual(Dash->Force.Size() * Dash->Duration, ExpectedTravel, 5.f));
		// A fixed dash window means short gaps move slower but still arrive sooner than a dodge.
		TestTrue(TEXT("The magnet dash arrives quicker than a dodge"), Dash->Duration < Profile->Dodge.Duration);
	}
	// Out of range: nothing to reach for, so the swing neither turns nor picks a dash target. Every
	// enemy is parked far away first so the nearest-target search cannot pick one of them up.
	for (TActorIterator<AAscendEnemyCharacter> It(World); It; ++It) { It->SetActorLocation(FVector(6000, 6000, 0)); }
	Attacker->SetActorRotation(FRotator(0, 65, 0));
	MagnetController->PrepareAttackFacing();
	TestTrue(TEXT("Melee magnetism ignores enemies outside its range"),
		Attacker->GetActorForwardVector().Equals(FRotator(0, 65, 0).Vector(), .02f));
	TestFalse(TEXT("An out-of-range swing picks no dash target"), MagnetController->PendingMagnetTarget.IsValid());

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
