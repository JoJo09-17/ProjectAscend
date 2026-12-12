#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeWindow.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMeleeRecoveryTest,"Ascend.Combat.Saber.MovementRecovery",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendMeleeRecoveryTest::RunTest(const FString&)
{
 auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
 auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
 if (!Saved || !Mesh) return false;
 auto* World=UWorld::CreateWorld(EWorldType::Game,false);
 auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
 auto* Hero=World->SpawnActor<AAscendCharacterBase>();
 auto* PC=World->SpawnActor<APlayerController>(); PC->Possess(Hero);
 auto* State=World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(State);
 Hero->GetMesh()->SetSkeletalMesh(Mesh); Hero->GetMesh()->SetAnimInstanceClass(Saved->LocomotionAnimClass);
 Hero->GetAbilitySystemComponent()->InitAbilityActorInfo(State,Hero);
 auto* Combat=Hero->MeleeCombat.Get(); Combat->Character=Hero; Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Hero);
 auto* Anim=Hero->GetMesh()->GetAnimInstance();
 if (!Anim) { AddError(TEXT("No anim instance")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
 auto Reset=[&]() { Combat->CancelAttack(); Anim->Montage_Stop(0.f); Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking); Combat->RequestAttack(false); };
 Reset();
 Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Combat->GetComboTransitionTime()+.01f);
 TestFalse(TEXT("Unconfigured attacks cannot recover early"),Combat->TryRecoverFromMovement(FVector::ForwardVector));
 Combat->CurrentAttack.MovementRecoveryTime=0.f;
 Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,.01f);
 TestFalse(TEXT("An early configuration cannot skip future damage"),Combat->TryRecoverFromMovement(FVector::ForwardVector));
 Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Combat->GetComboTransitionTime()+.01f);
 TestFalse(TEXT("No movement preserves natural recovery"),Combat->TryRecoverFromMovement(FVector::ZeroVector));
 TestFalse(TEXT("Stick noise does not cancel recovery"),Combat->TryRecoverFromMovement(FVector(.01f,0,0)));
 auto* Window=NewObject<UAscendMeleeWindow>(); Combat->WindowToken=Window;
 TestFalse(TEXT("Live damage window blocks recovery"),Combat->TryRecoverFromMovement(FVector::ForwardVector)); Combat->WindowToken.Reset();
 Combat->bQueuedFollowUp=true;
 TestFalse(TEXT("A buffered attack has priority over movement"),Combat->TryRecoverFromMovement(FVector::ForwardVector)); Combat->bQueuedFollowUp=false;
 auto* Fading=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage);
 TestTrue(TEXT("Movement ends the recovery"),Combat->TryRecoverFromMovement(FVector::ForwardVector));
 TestFalse(TEXT("Movement recovers ability and lock together"),Combat->IsAttacking() || Combat->IsAttackMovementLocked());
 TestTrue(TEXT("Fading pose cannot displace the capsule"),Fading && Fading->IsRootMotionDisabled());
 TestFalse(TEXT("Recovery leaves no damage or buffered attack"),Combat->IsDamageWindowOpen() || Combat->bQueuedFollowUp);
 TestEqual(TEXT("Completed strike preserves the combo cursor"),Combat->ComboIndex,1);
 TestTrue(TEXT("Next attack starts during the visual fade"),Combat->RequestAttack(false));
 auto* Next=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage);
 TestTrue(TEXT("New attack retains its root motion and movement lock"),Next && !Next->IsRootMotionDisabled() && Combat->IsAttackMovementLocked());
 Combat->CancelAttack();
 TestFalse(TEXT("Cancel still clears damage, movement lock and buffer"),Combat->IsAttacking() || Combat->IsAttackMovementLocked() || Combat->IsDamageWindowOpen() || Combat->bQueuedFollowUp);
 World->DestroyWorld(false); GEngine->DestroyWorldContext(World); CollectGarbage(RF_NoFlags);
 return true;
}
#endif
