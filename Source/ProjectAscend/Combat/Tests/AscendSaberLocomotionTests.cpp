#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendSaberAnimInstance.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeProfile.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Animation/BlendSpace.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSaberLocomotionTest, "Ascend.Combat.Saber.Locomotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSaberLocomotionTest::RunTest(const FString&)
{
	UAscendMeleeProfile* Profile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
	UBlendSpace* Blend = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Combat/Melee/Locomotion/BS_Saber_WalkRun.BS_Saber_WalkRun"));
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!Profile || !Blend || !Mesh || !Profile->LocomotionAnimClass) { AddError(TEXT("Saber locomotion assets missing")); return false; }
	TestTrue(TEXT("Saber DA selects the directional animation class"), Profile->LocomotionAnimClass->IsChildOf(UAscendSaberAnimInstance::StaticClass()));
	TestEqual(TEXT("Idle, walk and run populate every direction including the wrap seam"), Blend->GetNumberOfBlendSamples(), 27);
	TestTrue(TEXT("Direction wraps around 180 degrees"), Blend->GetBlendParameter(1).bWrapInput);
	for (const FBlendSample& Sample : Blend->GetBlendSamples())
	{
		TestTrue(TEXT("Locomotion sequences use project Manny and remain in place"), Sample.Animation && Sample.Animation->GetSkeleton() == Mesh->GetSkeleton() && !Sample.Animation->bEnableRootMotion && Sample.Animation->bForceRootLock);
	}
	for (float Speed : {0.f, 200.f, 600.f})
	{
		for (float Angle : {-180.f, -135.f, -90.f, -45.f, 0.f, 45.f, 90.f, 135.f, 180.f})
		{
			int32 CachedIndex = INDEX_NONE;
			TArray<FBlendSampleData> Samples;
			TestTrue(TEXT("Every directional speed evaluates valid samples"), Blend->GetSamplesFromBlendInput(FVector(Speed, Angle, 0), Samples, CachedIndex, true));
			float TotalWeight = 0;
			for (const auto& Sample : Samples) { TotalWeight += Sample.TotalWeight; }
			TestTrue(TEXT("Directional weights are normalized"), FMath::IsNearlyEqual(TotalWeight, 1.f, .001f));
		}
	}
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("SaberLocomotionWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	AAscendEnemyCharacter* Character = World->SpawnActor<AAscendEnemyCharacter>();
	Character->MeleeCombat->Profile = Profile;
	Character->GetMesh()->SetSkeletalMesh(Mesh);
	Character->DispatchBeginPlay();
	auto* Anim = Cast<UAscendSaberAnimInstance>(Character->GetMesh()->GetAnimInstance());
	TestNotNull(TEXT("Shared combat component applies Saber locomotion on spawn"), Anim);
	if (Anim)
	{
		Character->SetActorRotation(FRotator(0, 90, 0));
		Character->GetCharacterMovement()->Velocity = FVector(200, 0, 0);
		Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Facing and velocity determine the correct strafe direction"), FMath::IsNearlyEqual(Anim->SaberMovementDirection, -90.f, .01f));
		TestTrue(TEXT("Braking remains locomotion even without movement input"), Anim->bSaberShouldMove);
		Character->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		Anim->NativeUpdateAnimation(.016f);
		TestFalse(TEXT("Stopping switches to sword idle"), Anim->bSaberShouldMove);
		TestTrue(TEXT("Idle keeps the previous direction rather than snapping to forward"), FMath::IsNearlyEqual(Anim->SaberMovementDirection, -90.f, .01f));

		// Isolate timeout policy without changing the saved DA or needing a world time jump.
		auto* LocalProfile = DuplicateObject<UAscendMeleeProfile>(Profile, GetTransientPackage());
		LocalProfile->CombatPoseDuration = 0.f; LocalProfile->bAlwaysCombatPose = false;
		Character->MeleeCombat->Profile = LocalProfile;
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Anim->Montage_Stop(0.f); Anim->SetCombatPose(false); Anim->NativeUpdateAnimation(.016f);
		TestFalse(TEXT("Exploration starts in relaxed stance"), Anim->bSaberCombatPose);
		TestEqual(TEXT("Relaxed jump is selected"), Anim->SaberJumpStart.Get(), LocalProfile->RelaxedMovement.JumpStart.Get());
		Anim->SetCombatPose(true); Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Targeting can hold combat stance"), Anim->bSaberCombatPose);
		TestTrue(TEXT("Idle uses the authored entrance transition"), Anim->IsPlayingSlotAnimation(LocalProfile->IdleToCombat, TEXT("SaberLocomotionSlot")));
		Character->GetCharacterMovement()->Velocity = FVector(600,0,0);
		Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Movement immediately replaces the idle transition with a directional run start"),
			Anim->IsPlayingSlotAnimation(LocalProfile->CombatMovement.RunStart[2], TEXT("SaberLocomotionSlot")));
		Character->GetCharacterMovement()->Velocity = FVector::ZeroVector; Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Run stop retains the movement direction"), Anim->IsPlayingSlotAnimation(LocalProfile->CombatMovement.RunStop[2], TEXT("SaberLocomotionSlot")));
		Character->GetCharacterMovement()->Velocity = FVector(200,0,0); Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Repressing movement interrupts stop without waiting for its end"),
			Anim->IsPlayingSlotAnimation(LocalProfile->CombatMovement.WalkStart[2], TEXT("SaberLocomotionSlot")));
		UAnimMontage* Attack = LocalProfile->LightAttacks[0].Montage;
		TestTrue(TEXT("Attack can start during a movement transition"), Anim->Montage_Play(Attack)>0.f);
		Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Movement transitions do not cancel the attack"), Anim->Montage_IsPlaying(Attack));
		TestFalse(TEXT("Attack cancels the movement transition"), Anim->IsPlayingSlotAnimation(LocalProfile->CombatMovement.WalkStart[2], TEXT("SaberLocomotionSlot")));
		Anim->Montage_Stop(0.f, Attack);
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling); Anim->NativeUpdateAnimation(.016f);
		TestEqual(TEXT("Combat jump is selected on takeoff"), Anim->SaberJumpStart.Get(), LocalProfile->CombatMovement.JumpStart.Get());
		Anim->SetCombatPose(false); Anim->NativeUpdateAnimation(.016f);
		TestFalse(TEXT("Combat timeout returns stance to exploration"), Anim->bSaberCombatPose);
		TestEqual(TEXT("Airborne jump does not swap when combat expires"), Anim->SaberJumpLoop.Get(), LocalProfile->CombatMovement.JumpLoop.Get());
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking); Anim->NativeUpdateAnimation(.016f);
		TestEqual(TEXT("Landing preserves the jump stance"), Anim->SaberJumpEnd.Get(), LocalProfile->CombatMovement.JumpEnd.Get());
	}
	Character->Destroy(); World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
