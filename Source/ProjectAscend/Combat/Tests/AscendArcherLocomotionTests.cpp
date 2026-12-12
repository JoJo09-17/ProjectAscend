#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendArcherAnimInstance.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Animation/BlendSpace.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendArcherLocomotionTest, "Ascend.Combat.Archer.Locomotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendArcherLocomotionTest::RunTest(const FString&)
{
	auto* SavedProfile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Archer_Manny.DA_Archer_Manny"));
	auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!SavedProfile || !Mesh || !SavedProfile->LocomotionAnimClass || SavedProfile->CombatMovement.RunStart.Num()!=9 || SavedProfile->GetRangedStageCount(false)!=4)
	{
		AddError(TEXT("Archer state assets are missing")); return false;
	}
	TestTrue(TEXT("Archer uses its own animation class"), SavedProfile->LocomotionAnimClass->IsChildOf(UAscendArcherAnimInstance::StaticClass()));
	for (const TCHAR* Path : {TEXT("/Game/Combat/Ranged/Locomotion/BS_Archer_RelaxedWalkRun.BS_Archer_RelaxedWalkRun"), TEXT("/Game/Combat/Ranged/Locomotion/BS_Archer_CombatWalkRun.BS_Archer_CombatWalkRun")})
	{
		auto* Blend = LoadObject<UBlendSpace>(nullptr, Path); if (!Blend) { AddError(TEXT("Missing Archer BlendSpace")); return false; }
		TestEqual(TEXT("Both stances cover every speed and direction"), Blend->GetNumberOfBlendSamples(),27);
		TestTrue(TEXT("Backwards direction wraps"), Blend->GetBlendParameter(1).bWrapInput);
		for (const auto& Sample : Blend->GetBlendSamples())
		{
			TestTrue(TEXT("Archer locomotion uses Manny and stays in place"), Sample.Animation && Sample.Animation->GetSkeleton()==Mesh->GetSkeleton() && !Sample.Animation->bEnableRootMotion && Sample.Animation->bForceRootLock);
		}
		for (float Speed : {0.f,200.f,600.f})
		{
			for (float Angle : {-180.f,-135.f,-90.f,-45.f,0.f,45.f,90.f,135.f,180.f})
			{
				int32 CachedIndex=INDEX_NONE; TArray<FBlendSampleData> Samples;
				TestTrue(TEXT("All directional inputs resolve"),Blend->GetSamplesFromBlendInput(FVector(Speed,Angle,0),Samples,CachedIndex,true));
				float Weight=0; for (const auto& Sample : Samples) { Weight+=Sample.TotalWeight; }
				TestTrue(TEXT("Pose weights are normalized"),FMath::IsNearlyEqual(Weight,1.f,.001f));
			}
		}
	}
	auto* Profile=DuplicateObject<UAscendMeleeProfile>(SavedProfile,GetTransientPackage());
	Profile->CombatPoseDuration=0; Profile->bAlwaysCombatPose=false; Profile->AttackSpeedMultiplier=1.5f;
	const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("ArcherLocomotionWorld"),EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	auto* Character=World->SpawnActor<AAscendEnemyCharacter>();
	Character->MeleeCombat->Profile=Profile; Character->GetMesh()->SetSkeletalMesh(Mesh); Character->DispatchBeginPlay();
	auto* Anim=Cast<UAscendArcherAnimInstance>(Character->GetMesh()->GetAnimInstance());
	TestNotNull(TEXT("Shared component applies Archer animation class on spawn"),Anim);
	if (Anim)
	{
		auto* Movement=Character->GetCharacterMovement();
		Movement->SetMovementMode(MOVE_Walking); Movement->Velocity=FVector::ZeroVector;
		Character->SetActorRotation(FRotator(0,90,0)); Anim->NativeUpdateAnimation(.016f);
		TestFalse(TEXT("Archer starts relaxed"),Anim->bSaberCombatPose);
		Anim->SetCombatPose(true); Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Archer uses its own idle transition slot"),Anim->IsPlayingSlotAnimation(Profile->IdleToCombat,TEXT("ArcherLocomotionSlot")));
		Movement->Velocity=FVector(600,0,0); Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Move input overrides idle transition with directional run start"),Anim->IsPlayingSlotAnimation(Profile->CombatMovement.RunStart[2],TEXT("ArcherLocomotionSlot")));
		TestTrue(TEXT("Strafing follows velocity relative to facing"),FMath::IsNearlyEqual(Anim->SaberMovementDirection,-90.f,.01f));
		Movement->Velocity=FVector::ZeroVector; Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Running stops in the previous direction"),Anim->IsPlayingSlotAnimation(Profile->CombatMovement.RunStop[2],TEXT("ArcherLocomotionSlot")));
		Movement->Velocity=FVector(200,0,0); Anim->NativeUpdateAnimation(.016f);
		TestTrue(TEXT("Repressing input overrides stop immediately"),Anim->IsPlayingSlotAnimation(Profile->CombatMovement.WalkStart[2],TEXT("ArcherLocomotionSlot")));
		TestTrue(TEXT("Ranged attack starts during movement transition"),Character->PlayRangedAttackAnimation());
		Anim->NativeUpdateAnimation(.016f);
		TestFalse(TEXT("Shooting cancels locomotion transition"),Anim->IsPlayingSlotAnimation(Profile->CombatMovement.WalkStart[2],TEXT("ArcherLocomotionSlot")));
		for (int32 Stage=0; Stage<4; ++Stage)
		{
			auto* Attack=Profile->GetRangedStage(false,Stage).Montage.Get();
			TestTrue(TEXT("All four ranged combo assets still play"),Anim->Montage_IsPlaying(Attack));
			TestTrue(TEXT("Ranged attacks retain movement lock across combo transitions"),Character->MeleeCombat->IsAttackMovementLocked());
			TestTrue(TEXT("Attack speed still drives montage rate"),FMath::IsNearlyEqual(Anim->Montage_GetPlayRate(Attack),Character->GetCombatAttackSpeed(),.001f));
			if (Stage<3)
			{
				Character->ReleaseRangedShot(Attack); Character->SetRangedComboWindow(Attack,true);
				TestTrue(TEXT("Ranged combo remains interruptibly chainable"),Character->PlayRangedAttackAnimation(false,0,true));
				Anim->NativeUpdateAnimation(.016f);
			}
		}
		TestTrue(TEXT("Dodge can interrupt normal shot"),Character->TryInterruptNormalAttack());
		TestFalse(TEXT("Dodge clears ranged attack state"),Character->IsRangedAttacking());
		TestFalse(TEXT("Dodge releases attack movement lock"),Character->MeleeCombat->IsAttackMovementLocked());
		Movement->SetMovementMode(MOVE_Falling); Anim->NativeUpdateAnimation(.016f);
		TestEqual(TEXT("Combat takeoff selects bow jump"),Anim->SaberJumpStart.Get(),Profile->CombatMovement.JumpStart.Get());
		Anim->SetCombatPose(false); Anim->NativeUpdateAnimation(.016f);
		TestFalse(TEXT("Archer resumes relaxed stance after timeout"),Anim->bSaberCombatPose);
		TestEqual(TEXT("Airborne stance is retained after timeout"),Anim->SaberJumpLoop.Get(),Profile->CombatMovement.JumpLoop.Get());
		Movement->SetMovementMode(MOVE_Walking); Anim->NativeUpdateAnimation(.016f);
		TestEqual(TEXT("Landing keeps its takeoff stance"),Anim->SaberJumpEnd.Get(),Profile->CombatMovement.JumpEnd.Get());
		TestTrue(TEXT("Heavy shot still starts"),Character->PlayRangedAttackAnimation(true));
		TestFalse(TEXT("Heavy shot cancellation policy is preserved"),Character->TryInterruptNormalAttack());
	}
	Character->Destroy(); World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
